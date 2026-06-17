/*==================================================================================================
 * CDD_MPU9250.c
 * Driver MPU-9250 / MPU-6500 over SPI (LPSPI0).
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_MPU9250.h"
#include "Spi.h"

#define MPU9250_SPI_CHANNEL         (SpiConf_SpiChannel_SpiChannel_1)
#define MPU9250_SPI_SEQUENCE        (SpiConf_SpiSequence_SpiSequence_1)

#define MPU9250_REG_WRITE_MASK      (0x7FU)
#define MPU9250_DATA_BUF_SIZE       (14U)
#define MPU9250_CALIB_SAMPLES       (50U)
#define MPU9250_RX_BUF_SIZE         (16U)
#define MPU9250_TX_BUF_SIZE         (16U)
#define MPU9250_MG_SCALE            (1000)
#define MPU9250_DPS_SCALE           (10)

#define MPU9250_DELAY_WAKEUP        (1000000U)
#define MPU9250_DELAY_CONFIG        (500000U)
#define MPU9250_DELAY_CALIB         (5000U)

#define MPU9250_GYRO_STATUS_IMPACT   (0x01U)
#define MPU9250_GYRO_STATUS_ROLLOVER (0x02U)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static MPU9250_Status_t MPU9250_Transfer(const uint8 *txBuf, uint8 *rxBuf,
                                          uint16 len);
static MPU9250_Status_t MPU9250_WriteReg(uint8 reg, uint8 val);
static MPU9250_Status_t MPU9250_ReadRegs(uint8 reg, uint8 *pOut, uint8 len);
static sint16           MPU9250_CombineBytes(uint8 high, uint8 low);
static sint16           MPU9250_AbsSint16(sint16 value);
static void             MPU9250_CalibrateGyro(void);
static void             MPU9250_DelayLoop(uint32 count);

/*******************************************************************************
 * Variables
 ******************************************************************************/

static boolean s_Initialized = FALSE;
static uint8   s_GyroStatus  = 0x00U;
static uint8   s_WhoAmI      = 0x00U;
static sint16  s_GxOffset    = 0;
static sint16  s_GyOffset    = 0;
static sint16  s_GzOffset    = 0;

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Busy-wait delay loop.
 */
static void MPU9250_DelayLoop(uint32 count)
{
    volatile uint32 i = count;

    while (i > 0U)
    {
        i--;
    }
}

/*
 * @brief  Compute absolute value of sint16.
 */
static sint16 MPU9250_AbsSint16(sint16 value)
{
    sint16 result = 0;

    if (value < (sint16)0)
    {
        result = (sint16)(-value);
    }
    else
    {
        result = value;
    }

    return result;
}

/*
 * @brief  SPI sync transfer (write then optional read).
 */
static MPU9250_Status_t MPU9250_Transfer(const uint8 *txBuf, uint8 *rxBuf,
                                          uint16 len)
{
    MPU9250_Status_t result = MPU9250_OK;
    Std_ReturnType   ret    = E_NOT_OK;

    (void)len;

    if (txBuf == NULL_PTR)
    {
        result = MPU9250_ERROR;
    }
    else
    {
        ret = Spi_WriteIB(MPU9250_SPI_CHANNEL, txBuf);

        if (ret != E_OK)
        {
            result = MPU9250_ERROR;
        }
        else
        {
            ret = Spi_SyncTransmit(MPU9250_SPI_SEQUENCE);

            if (ret != E_OK)
            {
                result = MPU9250_ERROR;
            }
            else if (rxBuf != NULL_PTR)
            {
                ret = Spi_ReadIB(MPU9250_SPI_CHANNEL, rxBuf);

                if (ret != E_OK)
                {
                    result = MPU9250_ERROR;
                }
                else
                {
                    result = MPU9250_OK;
                }
            }
            else
            {
                result = MPU9250_OK;
            }
        }
    }

    return result;
}

/*
 * @brief  Write 1 register. Protocol: [reg & 0x7F] [val]
 */
static MPU9250_Status_t MPU9250_WriteReg(uint8 reg, uint8 val)
{
    uint8 tx[2] = {0U};

    tx[0] = reg & MPU9250_REG_WRITE_MASK;
    tx[1] = val;

    return MPU9250_Transfer(tx, NULL_PTR, 2U);
}

/*
 * @brief  Read N consecutive registers (burst).
 *         Protocol: [reg | 0x80] [dummy * N] -> rx[1..N]
 */
static MPU9250_Status_t MPU9250_ReadRegs(uint8 reg, uint8 *pOut, uint8 len)
{
    MPU9250_Status_t result = MPU9250_OK;
    uint8            tx[MPU9250_TX_BUF_SIZE] = {0U};
    uint8            rx[MPU9250_RX_BUF_SIZE] = {0U};
    uint8            i      = 0U;

    if ((pOut == NULL_PTR) || (len == 0U) || (len > (MPU9250_TX_BUF_SIZE - 1U)))
    {
        result = MPU9250_ERROR;
    }
    else
    {
        tx[0] = reg | MPU9250_SPI_READ_BIT;

        for (i = 1U; i <= len; i++)
        {
            tx[i] = 0x00U;
        }

        result = MPU9250_Transfer(tx, rx, (uint16)(len + 1U));

        if (result == MPU9250_OK)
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
 * @brief  Combine 2 bytes (big-endian) into signed 16-bit.
 */
static sint16 MPU9250_CombineBytes(uint8 high, uint8 low)
{
    uint16 raw = 0U;

    raw = ((uint16)high << 8U) | (uint16)low;

    return (sint16)raw;
}

/*
 * @brief  Calibrate gyro offset - board must be still.
 */
static void MPU9250_CalibrateGyro(void)
{
    sint32 gxSum = 0;
    sint32 gySum = 0;
    sint32 gzSum = 0;
    uint8  buf[MPU9250_DATA_BUF_SIZE] = {0U};
    uint8  i = 0U;

    for (i = 0U; i < MPU9250_CALIB_SAMPLES; i++)
    {
        (void)MPU9250_ReadRegs(MPU9250_REG_ACCEL_XOUT_H, buf,
                               MPU9250_DATA_BUF_SIZE);

        gxSum += (sint32)MPU9250_CombineBytes(buf[8],  buf[9]);
        gySum += (sint32)MPU9250_CombineBytes(buf[10], buf[11]);
        gzSum += (sint32)MPU9250_CombineBytes(buf[12], buf[13]);

        MPU9250_DelayLoop(MPU9250_DELAY_CALIB);
    }

    s_GxOffset = (sint16)(gxSum / (sint32)MPU9250_CALIB_SAMPLES);
    s_GyOffset = (sint16)(gySum / (sint32)MPU9250_CALIB_SAMPLES);
    s_GzOffset = (sint16)(gzSum / (sint32)MPU9250_CALIB_SAMPLES);
}

/*
 * @brief  Initialize MPU9250: wake up, verify WHO_AM_I, configure, calibrate.
 */
MPU9250_Status_t CDD_MPU9250_Init(void)
{
    MPU9250_Status_t result = MPU9250_OK;
    MPU9250_Status_t status = MPU9250_OK;
    uint8            whoAmI = 0U;

    s_Initialized = FALSE;
    s_GyroStatus  = 0x00U;
    s_WhoAmI      = 0x00U;
    s_GxOffset    = 0;
    s_GyOffset    = 0;
    s_GzOffset    = 0;

    /* Step 1: Wake up */
    status = MPU9250_WriteReg(MPU9250_REG_PWR_MGMT_1, 0x00U);

    if (status != MPU9250_OK)
    {
        result = MPU9250_ERROR;
    }
    else
    {
        MPU9250_DelayLoop(MPU9250_DELAY_WAKEUP);

        /* Step 2: Verify WHO_AM_I */
        status = MPU9250_ReadRegs(MPU9250_REG_WHO_AM_I, &whoAmI, 1U);

        if (status != MPU9250_OK)
        {
            result = MPU9250_ERROR;
        }
        else
        {
            s_WhoAmI = whoAmI;

            if ((whoAmI != MPU9250_DEVICE_ID_MPU6500) &&
                (whoAmI != MPU9250_DEVICE_ID_MPU9250))
            {
                result = MPU9250_ID_MISMATCH;
            }
            else
            {
                /* Step 3-7: Configure */
                status = MPU9250_WriteReg(MPU9250_REG_SMPLRT_DIV,
                                          MPU9250_SMPLRT_DIV_VAL);

                if (status != MPU9250_OK) { result = MPU9250_ERROR; }
                else
                {
                    status = MPU9250_WriteReg(MPU9250_REG_CONFIG,
                                              MPU9250_CONFIG_VAL);

                    if (status != MPU9250_OK) { result = MPU9250_ERROR; }
                    else
                    {
                        status = MPU9250_WriteReg(MPU9250_REG_GYRO_CONFIG,
                                                  MPU9250_GYRO_CONFIG_VAL);

                        if (status != MPU9250_OK) { result = MPU9250_ERROR; }
                        else
                        {
                            status = MPU9250_WriteReg(MPU9250_REG_ACCEL_CONFIG,
                                                      MPU9250_ACCEL_CONFIG_VAL);

                            if (status != MPU9250_OK) { result = MPU9250_ERROR; }
                            else
                            {
                                status = MPU9250_WriteReg(MPU9250_REG_PWR_MGMT_1,
                                                          MPU9250_PWR_MGMT_1_VAL);

                                if (status != MPU9250_OK)
                                {
                                    result = MPU9250_ERROR;
                                }
                                else
                                {
                                    MPU9250_DelayLoop(MPU9250_DELAY_CONFIG);

                                    /* Step 8: Calibrate */
                                    MPU9250_CalibrateGyro();

                                    s_Initialized = TRUE;
                                    result = MPU9250_OK;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return result;
}

/*
 * @brief  Read accel + gyro burst, apply calibration, compute mg and dps,
 *         detect impact + rollover, build gyroStatus byte.
 */
MPU9250_Status_t CDD_MPU9250_Read(MPU9250_Data_t *pData)
{
    MPU9250_Status_t result = MPU9250_OK;
    uint8            buf[MPU9250_RX_BUF_SIZE] = {0U};
    sint16           axAbs = 0;
    sint16           ayAbs = 0;
    sint16           azAbs = 0;
    sint16           gzAbs = 0;

    if (pData == NULL_PTR)
    {
        result = MPU9250_ERROR;
    }
    else if (s_Initialized == FALSE)
    {
        result = MPU9250_NOT_INIT;
    }
    else
    {
        result = MPU9250_ReadRegs(MPU9250_REG_ACCEL_XOUT_H, buf,
                                  MPU9250_DATA_BUF_SIZE);

        if (result == MPU9250_OK)
        {
            pData->ax_raw = MPU9250_CombineBytes(buf[0], buf[1]);
            pData->ay_raw = MPU9250_CombineBytes(buf[2], buf[3]);
            pData->az_raw = MPU9250_CombineBytes(buf[4], buf[5]);

            pData->gx_raw = MPU9250_CombineBytes(buf[8],  buf[9])  - s_GxOffset;
            pData->gy_raw = MPU9250_CombineBytes(buf[10], buf[11]) - s_GyOffset;
            pData->gz_raw = MPU9250_CombineBytes(buf[12], buf[13]) - s_GzOffset;

            pData->ax_mg = (sint16)((sint32)pData->ax_raw * MPU9250_MG_SCALE
                                                         / MPU9250_ACCEL_SCALE_DIV);
            pData->ay_mg = (sint16)((sint32)pData->ay_raw * MPU9250_MG_SCALE
                                                         / MPU9250_ACCEL_SCALE_DIV);
            pData->az_mg = (sint16)((sint32)pData->az_raw * MPU9250_MG_SCALE
                                                         / MPU9250_ACCEL_SCALE_DIV);

            pData->gx_dps = (sint16)((sint32)pData->gx_raw * MPU9250_DPS_SCALE
                                                          / MPU9250_GYRO_SCALE_X10);
            pData->gy_dps = (sint16)((sint32)pData->gy_raw * MPU9250_DPS_SCALE
                                                          / MPU9250_GYRO_SCALE_X10);
            pData->gz_dps = (sint16)((sint32)pData->gz_raw * MPU9250_DPS_SCALE
                                                          / MPU9250_GYRO_SCALE_X10);

            axAbs = MPU9250_AbsSint16(pData->ax_mg);
            ayAbs = MPU9250_AbsSint16(pData->ay_mg);
            azAbs = MPU9250_AbsSint16(pData->az_mg);

            pData->impactDetected = (boolean)((axAbs > MPU9250_IMPACT_THR_MG) ||
                                              (ayAbs > MPU9250_IMPACT_THR_MG) ||
                                              (azAbs > MPU9250_IMPACT_THR_MG));

            gzAbs = MPU9250_AbsSint16(pData->gz_dps);
            pData->rolloverDetected = (boolean)(gzAbs > MPU9250_ROLLOVER_THR_DPS);

            pData->gyroStatus = 0x00U;

            if (pData->impactDetected == TRUE)
            {
                pData->gyroStatus |= MPU9250_GYRO_STATUS_IMPACT;
            }
            if (pData->rolloverDetected == TRUE)
            {
                pData->gyroStatus |= MPU9250_GYRO_STATUS_ROLLOVER;
            }

            s_GyroStatus = pData->gyroStatus;
        }
    }

    return result;
}

/*
 * @brief  Get WHO_AM_I from init.
 */
uint8 CDD_MPU9250_GetWhoAmI(void)
{
    return s_WhoAmI;
}

/*
 * @brief  Get gyro status byte from last Read.
 */
uint8 CDD_MPU9250_GetGyroStatus(void)
{
    return s_GyroStatus;
}
