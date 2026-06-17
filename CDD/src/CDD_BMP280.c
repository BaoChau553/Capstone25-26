/*==================================================================================================
 * CDD_BMP280.c
 * Driver BMP280 (x2 instance: LEFT + RIGHT) over SPI on S32K144.
 *
 * Init:
 *   1. Reset chip
 *   2. Read CHIP_ID (expect 0x58)
 *   3. Read 24-byte calibration data
 *   4. Configure CTRL_MEAS + CONFIG
 *   5. Read baseline pressure (10-sample average)
 *
 * Read:
 *   1. Burst read 6 bytes (press + temp raw)
 *   2. Apply Bosch compensation (32-bit fixed point) from datasheet
 *   3. delta = pressure - baseline
 *   4. sideImpact = (delta > threshold)
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_BMP280.h"
#include "Spi.h"

#define BMP280_SPI_CHANNEL_LEFT     (SpiConf_SpiChannel_SpiChannel_2)
#define BMP280_SPI_SEQUENCE_LEFT    (SpiConf_SpiSequence_SpiSequence_2)
#define BMP280_SPI_CHANNEL_RIGHT    (SpiConf_SpiChannel_SpiChannel_3)
#define BMP280_SPI_SEQUENCE_RIGHT   (SpiConf_SpiSequence_SpiSequence_3)

#define BMP280_REG_WRITE_MASK       (0x7FU)
#define BMP280_INSTANCE_COUNT       (2U)
#define BMP280_CALIB_LEN            (24U)
#define BMP280_DATA_LEN             (6U)
#define BMP280_BUF_SIZE             (32U)
#define BMP280_BASELINE_SAMPLES     (10U)

#define BMP280_DELAY_RESET          (500000U)
#define BMP280_DELAY_STARTUP        (1000000U)
#define BMP280_DELAY_BASELINE       (100000U)

/* Internal state per instance */
typedef struct
{
    boolean             initialized;
    uint8               chipId;
    BMP280_Calib_t      calib;
    sint32              t_fine;
    uint32              baseline_pa;
} BMP280_Instance_t;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static Spi_ChannelType  BMP280_GetChannel(BMP280_Side_t side);
static Spi_SequenceType BMP280_GetSequence(BMP280_Side_t side);
static BMP280_Status_t  BMP280_Transfer(BMP280_Side_t side,
                                         const uint8 *txBuf,
                                         uint8 *rxBuf,
                                         uint16 len);
static BMP280_Status_t  BMP280_WriteReg(BMP280_Side_t side, uint8 reg, uint8 val);
static BMP280_Status_t  BMP280_ReadRegs(BMP280_Side_t side, uint8 reg,
                                         uint8 *pOut, uint8 len);
static BMP280_Status_t  BMP280_ReadCalib(BMP280_Side_t side);
static sint32           BMP280_CompensateTemp(BMP280_Side_t side, sint32 adc_T);
static uint32           BMP280_CompensatePress(BMP280_Side_t side, sint32 adc_P);
static void             BMP280_DelayLoop(uint32 count);

/*******************************************************************************
 * Variables
 ******************************************************************************/

static BMP280_Instance_t s_BmpInst[BMP280_INSTANCE_COUNT];

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Busy-wait delay loop.
 */
static void BMP280_DelayLoop(uint32 count)
{
    volatile uint32 i = count;

    while (i > 0U)
    {
        i--;
    }
}

/*
 * @brief  Get SPI channel ID for given side.
 */
static Spi_ChannelType BMP280_GetChannel(BMP280_Side_t side)
{
    Spi_ChannelType result = (Spi_ChannelType)BMP280_SPI_CHANNEL_LEFT;

    if (side == BMP280_SIDE_RIGHT)
    {
        result = (Spi_ChannelType)BMP280_SPI_CHANNEL_RIGHT;
    }

    return result;
}

/*
 * @brief  Get SPI sequence ID for given side.
 */
static Spi_SequenceType BMP280_GetSequence(BMP280_Side_t side)
{
    Spi_SequenceType result = (Spi_SequenceType)BMP280_SPI_SEQUENCE_LEFT;

    if (side == BMP280_SIDE_RIGHT)
    {
        result = (Spi_SequenceType)BMP280_SPI_SEQUENCE_RIGHT;
    }

    return result;
}

/*
 * @brief  SPI transfer for a specific side.
 */
static BMP280_Status_t BMP280_Transfer(BMP280_Side_t side,
                                        const uint8 *txBuf,
                                        uint8 *rxBuf,
                                        uint16 len)
{
    BMP280_Status_t  result = BMP280_OK;
    Std_ReturnType   ret    = E_NOT_OK;
    Spi_ChannelType  ch     = BMP280_GetChannel(side);
    Spi_SequenceType seq    = BMP280_GetSequence(side);

    (void)len;

    if (txBuf == NULL_PTR)
    {
        result = BMP280_ERROR;
    }
    else
    {
        ret = Spi_WriteIB(ch, txBuf);

        if (ret != E_OK)
        {
            result = BMP280_ERROR;
        }
        else
        {
            ret = Spi_SyncTransmit(seq);

            if (ret != E_OK)
            {
                result = BMP280_ERROR;
            }
            else if (rxBuf != NULL_PTR)
            {
                ret = Spi_ReadIB(ch, rxBuf);

                if (ret != E_OK)
                {
                    result = BMP280_ERROR;
                }
            }
            else
            {
                result = BMP280_OK;
            }
        }
    }

    return result;
}

/*
 * @brief  Write 1 register.
 */
static BMP280_Status_t BMP280_WriteReg(BMP280_Side_t side, uint8 reg, uint8 val)
{
    uint8 tx[2] = {0U};

    tx[0] = reg & BMP280_REG_WRITE_MASK;
    tx[1] = val;

    return BMP280_Transfer(side, tx, NULL_PTR, 2U);
}

/*
 * @brief  Burst read N registers (max 31 bytes).
 */
static BMP280_Status_t BMP280_ReadRegs(BMP280_Side_t side, uint8 reg,
                                        uint8 *pOut, uint8 len)
{
    BMP280_Status_t result = BMP280_OK;
    uint8           tx[BMP280_BUF_SIZE] = {0U};
    uint8           rx[BMP280_BUF_SIZE] = {0U};
    uint8           i = 0U;

    if ((pOut == NULL_PTR) || (len == 0U) || (len > (BMP280_BUF_SIZE - 1U)))
    {
        result = BMP280_ERROR;
    }
    else
    {
        tx[0] = reg | BMP280_SPI_READ_BIT;

        for (i = 1U; i <= len; i++)
        {
            tx[i] = 0x00U;
        }

        result = BMP280_Transfer(side, tx, rx, (uint16)(len + 1U));

        if (result == BMP280_OK)
        {
            for (i = 0U; i < len; i++)
            {
                pOut[i] = rx[i + 1U];
            }
        }
    }

    return result;
}

/*
 * @brief  Read 24-byte calibration data (0x88..0x9F) into calib struct.
 */
static BMP280_Status_t BMP280_ReadCalib(BMP280_Side_t side)
{
    BMP280_Status_t  result = BMP280_OK;
    uint8            buf[BMP280_CALIB_LEN] = {0U};
    BMP280_Calib_t  *cal    = NULL_PTR;

    result = BMP280_ReadRegs(side, BMP280_REG_CALIB_00, buf, BMP280_CALIB_LEN);

    if (result == BMP280_OK)
    {
        cal = &s_BmpInst[side].calib;

        cal->dig_T1 = (uint16)(((uint16)buf[1]  << 8U) | (uint16)buf[0]);
        cal->dig_T2 = (sint16)(((uint16)buf[3]  << 8U) | (uint16)buf[2]);
        cal->dig_T3 = (sint16)(((uint16)buf[5]  << 8U) | (uint16)buf[4]);
        cal->dig_P1 = (uint16)(((uint16)buf[7]  << 8U) | (uint16)buf[6]);
        cal->dig_P2 = (sint16)(((uint16)buf[9]  << 8U) | (uint16)buf[8]);
        cal->dig_P3 = (sint16)(((uint16)buf[11] << 8U) | (uint16)buf[10]);
        cal->dig_P4 = (sint16)(((uint16)buf[13] << 8U) | (uint16)buf[12]);
        cal->dig_P5 = (sint16)(((uint16)buf[15] << 8U) | (uint16)buf[14]);
        cal->dig_P6 = (sint16)(((uint16)buf[17] << 8U) | (uint16)buf[16]);
        cal->dig_P7 = (sint16)(((uint16)buf[19] << 8U) | (uint16)buf[18]);
        cal->dig_P8 = (sint16)(((uint16)buf[21] << 8U) | (uint16)buf[20]);
        cal->dig_P9 = (sint16)(((uint16)buf[23] << 8U) | (uint16)buf[22]);
    }

    return result;
}

/*
 * @brief  Bosch temperature compensation (datasheet sec 8.2).
 *         Returns temperature in degC * 100 (e.g. 2350 = 23.50 degC).
 */
static sint32 BMP280_CompensateTemp(BMP280_Side_t side, sint32 adc_T)
{
    sint32          var1   = 0;
    sint32          var2   = 0;
    sint32          T      = 0;
    BMP280_Calib_t *cal    = &s_BmpInst[side].calib;

    var1 = ((((adc_T >> 3) - ((sint32)cal->dig_T1 << 1))) *
            ((sint32)cal->dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((sint32)cal->dig_T1)) *
              ((adc_T >> 4) - ((sint32)cal->dig_T1))) >> 12) *
            ((sint32)cal->dig_T3)) >> 14;

    s_BmpInst[side].t_fine = var1 + var2;
    T = (s_BmpInst[side].t_fine * 5 + 128) >> 8;

    return T;
}

/*
 * @brief  Bosch pressure compensation (datasheet sec 8.2).
 *         Returns pressure in Pa.
 */
static uint32 BMP280_CompensatePress(BMP280_Side_t side, sint32 adc_P)
{
    sint32          var1   = 0;
    sint32          var2   = 0;
    uint32          p      = 0U;
    BMP280_Calib_t *cal    = &s_BmpInst[side].calib;

    var1 = (((sint32)s_BmpInst[side].t_fine) >> 1) - (sint32)64000;
    var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * ((sint32)cal->dig_P6);
    var2 = var2 + ((var1 * ((sint32)cal->dig_P5)) << 1);
    var2 = (var2 >> 2) + (((sint32)cal->dig_P4) << 16);
    var1 = (((cal->dig_P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) +
            ((((sint32)cal->dig_P2) * var1) >> 1)) >> 18;
    var1 = ((((32768 + var1)) * ((sint32)cal->dig_P1)) >> 15);

    if (var1 == 0)
    {
        p = 0U;
    }
    else
    {
        p = (((uint32)(((sint32)1048576) - adc_P) - (var2 >> 12))) * 3125U;

        if (p < 0x80000000U)
        {
            p = (p << 1) / ((uint32)var1);
        }
        else
        {
            p = (p / (uint32)var1) * 2U;
        }

        var1 = (((sint32)cal->dig_P9) *
                ((sint32)(((p >> 3) * (p >> 3)) >> 13))) >> 12;
        var2 = (((sint32)(p >> 2)) * ((sint32)cal->dig_P8)) >> 13;

        p = (uint32)((sint32)p + ((var1 + var2 + cal->dig_P7) >> 4));
    }

    return p;
}

/*
 * @brief  Initialize one BMP280 instance.
 */
BMP280_Status_t CDD_BMP280_Init(BMP280_Side_t side)
{
    BMP280_Status_t result       = BMP280_OK;
    uint8           id           = 0U;
    uint8           i            = 0U;
    uint32          baselineSum  = 0U;
    BMP280_Data_t   tmp          = {0};

    if ((side != BMP280_SIDE_LEFT) && (side != BMP280_SIDE_RIGHT))
    {
        result = BMP280_ERROR;
    }
    else
    {
        s_BmpInst[side].initialized = FALSE;
        s_BmpInst[side].chipId      = 0U;
        s_BmpInst[side].t_fine      = 0;
        s_BmpInst[side].baseline_pa = 0U;

        /* Reset chip */
        (void)BMP280_WriteReg(side, BMP280_REG_RESET, BMP280_RESET_VAL);
        BMP280_DelayLoop(BMP280_DELAY_RESET);

        /* Read chip ID */
        result = BMP280_ReadRegs(side, BMP280_REG_ID, &id, 1U);

        if (result == BMP280_OK)
        {
            s_BmpInst[side].chipId = id;

            if (id != BMP280_CHIP_ID)
            {
                result = BMP280_ID_MISMATCH;
            }
            else
            {
                result = BMP280_ReadCalib(side);

                if (result == BMP280_OK)
                {
                    result = BMP280_WriteReg(side, BMP280_REG_CTRL_MEAS,
                                             BMP280_CTRL_MEAS_VAL);

                    if (result == BMP280_OK)
                    {
                        result = BMP280_WriteReg(side, BMP280_REG_CONFIG,
                                                 BMP280_CONFIG_VAL);

                        if (result == BMP280_OK)
                        {
                            BMP280_DelayLoop(BMP280_DELAY_STARTUP);
                            s_BmpInst[side].initialized = TRUE;

                            /* Measure baseline (10-sample average) */
                            for (i = 0U; i < BMP280_BASELINE_SAMPLES; i++)
                            {
                                if (CDD_BMP280_Read(side, &tmp) == BMP280_OK)
                                {
                                    baselineSum += tmp.pressure_pa;
                                }
                                BMP280_DelayLoop(BMP280_DELAY_BASELINE);
                            }
                            s_BmpInst[side].baseline_pa =
                                baselineSum / BMP280_BASELINE_SAMPLES;
                        }
                    }
                }
            }
        }
    }

    return result;
}

/*
 * @brief  Read pressure + temperature, apply compensation, compute delta + flag.
 */
BMP280_Status_t CDD_BMP280_Read(BMP280_Side_t side, BMP280_Data_t *pData)
{
    BMP280_Status_t result = BMP280_OK;
    uint8           buf[BMP280_DATA_LEN] = {0U};
    sint32          adc_P = 0;
    sint32          adc_T = 0;
    sint32          delta = 0;

    if (pData == NULL_PTR)
    {
        result = BMP280_ERROR;
    }
    else if ((side != BMP280_SIDE_LEFT) && (side != BMP280_SIDE_RIGHT))
    {
        result = BMP280_ERROR;
    }
    else if (s_BmpInst[side].initialized == FALSE)
    {
        result = BMP280_NOT_INIT;
    }
    else
    {
        result = BMP280_ReadRegs(side, BMP280_REG_PRESS_MSB, buf, BMP280_DATA_LEN);

        if (result == BMP280_OK)
        {
            adc_P = (sint32)(((uint32)buf[0] << 12U) |
                             ((uint32)buf[1] << 4U)  |
                             ((uint32)buf[2] >> 4U));
            adc_T = (sint32)(((uint32)buf[3] << 12U) |
                             ((uint32)buf[4] << 4U)  |
                             ((uint32)buf[5] >> 4U));

            /* Compensate Temp FIRST (sets t_fine), then Pressure */
            pData->temperature_x100 = BMP280_CompensateTemp(side, adc_T);
            pData->pressure_pa      = BMP280_CompensatePress(side, adc_P);

            if (s_BmpInst[side].baseline_pa > 0U)
            {
                delta = (sint32)pData->pressure_pa -
                        (sint32)s_BmpInst[side].baseline_pa;
            }
            else
            {
                delta = 0;
            }

            pData->delta_pa   = delta;
            pData->sideImpact = (boolean)(delta > BMP280_IMPACT_DELTA_PA);
        }
    }

    return result;
}

/*
 * @brief  Get chip ID for given side (for debug).
 */
uint8 CDD_BMP280_GetChipId(BMP280_Side_t side)
{
    uint8 result = 0U;

    if ((side == BMP280_SIDE_LEFT) || (side == BMP280_SIDE_RIGHT))
    {
        result = s_BmpInst[side].chipId;
    }

    return result;
}
