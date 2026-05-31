/**
 * @file    CDD_BMP280.c
 * @brief   BMP280 SPI driver (x2 instance: LEFT + RIGHT) tren S32K144
 *
 * Init:
 *   1. Reset chip
 *   2. Doc CHIP_ID (expect 0x58)
 *   3. Doc 24-byte calibration data (factory)
 *   4. Config CTRL_MEAS + CONFIG
 *   5. Doc baseline pressure (lay sau khi config on dinh)
 *
 * Read:
 *   1. Burst doc 6 byte (press_MSB..temp_LSB)
 *   2. Apply Bosch compensation (32-bit fixed-point)
 *   3. Tinh delta = pressure - baseline
 *   4. sideImpact = (delta > nguong)
 */

#include "CDD_BMP280.h"
#include "Spi.h"

/*==============================================================================
 *  MACRO TEN CHANNEL/SEQUENCE
 *============================================================================*/
#define BMP280_SPI_CHANNEL_LEFT    SpiConf_SpiChannel_SpiChannel_2
#define BMP280_SPI_SEQUENCE_LEFT   SpiConf_SpiSequence_SpiSequence_2

#define BMP280_SPI_CHANNEL_RIGHT   SpiConf_SpiChannel_SpiChannel_3
#define BMP280_SPI_SEQUENCE_RIGHT  SpiConf_SpiSequence_SpiSequence_3

/*==============================================================================
 *  PRIVATE STATE (2 instance)
 *============================================================================*/
typedef struct {
    boolean         initialized;
    uint8           chipId;
    BMP280_Calib_t  calib;
    sint32          t_fine;          /* dung trong compensate algorithm */
    uint32          baseline_pa;     /* ap suat luc init de tinh delta */
} BMP280_Instance_t;

static BMP280_Instance_t bmp_inst[2];      /* [0]=LEFT, [1]=RIGHT */

/*==============================================================================
 *  PRIVATE: Lay channel/sequence id theo side
 *============================================================================*/
static Spi_ChannelType BMP280_GetChannel(BMP280_Side_t side)
{
    return (side == BMP280_SIDE_LEFT)
            ? (Spi_ChannelType)BMP280_SPI_CHANNEL_LEFT
            : (Spi_ChannelType)BMP280_SPI_CHANNEL_RIGHT;
}

static Spi_SequenceType BMP280_GetSequence(BMP280_Side_t side)
{
    return (side == BMP280_SIDE_LEFT)
            ? (Spi_SequenceType)BMP280_SPI_SEQUENCE_LEFT
            : (Spi_SequenceType)BMP280_SPI_SEQUENCE_RIGHT;
}

/*==============================================================================
 *  PRIVATE: SPI transfer cho side cu the
 *============================================================================*/
static BMP280_Status_t BMP280_Transfer(BMP280_Side_t side,
                                       const uint8 *txBuf,
                                       uint8 *rxBuf,
                                       uint16 len)
{
    Std_ReturnType ret;
    Spi_ChannelType  ch  = BMP280_GetChannel(side);
    Spi_SequenceType seq = BMP280_GetSequence(side);

    ret = Spi_WriteIB(ch, txBuf);
    if (ret != E_OK) { return BMP280_ERROR; }

    ret = Spi_SyncTransmit(seq);
    if (ret != E_OK) { return BMP280_ERROR; }

    if (rxBuf != NULL_PTR)
    {
        ret = Spi_ReadIB(ch, rxBuf);
        if (ret != E_OK) { return BMP280_ERROR; }
    }

    (void)len;
    return BMP280_OK;
}

/*==============================================================================
 *  PRIVATE: Ghi 1 register
 *============================================================================*/
static BMP280_Status_t BMP280_WriteReg(BMP280_Side_t side, uint8 reg, uint8 val)
{
    uint8 tx[2];
    tx[0] = reg & 0x7FU;     /* bit7 = 0 = WRITE */
    tx[1] = val;
    return BMP280_Transfer(side, tx, NULL_PTR, 2U);
}

/*==============================================================================
 *  PRIVATE: Doc N register lien tiep (max 31 byte)
 *============================================================================*/
static BMP280_Status_t BMP280_ReadRegs(BMP280_Side_t side,
                                        uint8 reg,
                                        uint8 *pOut,
                                        uint8 len)
{
    uint8 tx[32];
    uint8 rx[32];
    BMP280_Status_t st;
    uint8 i;

    if ((pOut == NULL_PTR) || (len == 0U) || (len > 31U)) { return BMP280_ERROR; }

    tx[0] = reg | BMP280_SPI_READ_BIT;
    for (i = 1U; i <= len; i++) { tx[i] = 0x00U; }

    st = BMP280_Transfer(side, tx, rx, (uint16)(len + 1U));
    if (st != BMP280_OK) { return st; }

    for (i = 0U; i < len; i++)
    {
        pOut[i] = rx[i + 1U];
    }
    return BMP280_OK;
}

/*==============================================================================
 *  PRIVATE: Doc calibration data (24 byte tu 0x88)
 *============================================================================*/
static BMP280_Status_t BMP280_ReadCalib(BMP280_Side_t side)
{
    uint8 buf[24];
    BMP280_Status_t st;
    BMP280_Calib_t *cal;

    st = BMP280_ReadRegs(side, BMP280_REG_CALIB_00, buf, 24U);
    if (st != BMP280_OK) { return st; }

    cal = &bmp_inst[side].calib;
    cal->dig_T1 = (uint16)((uint16)buf[1]  << 8U) | (uint16)buf[0];
    cal->dig_T2 = (sint16)((uint16)buf[3]  << 8U | (uint16)buf[2]);
    cal->dig_T3 = (sint16)((uint16)buf[5]  << 8U | (uint16)buf[4]);
    cal->dig_P1 = (uint16)((uint16)buf[7]  << 8U) | (uint16)buf[6];
    cal->dig_P2 = (sint16)((uint16)buf[9]  << 8U | (uint16)buf[8]);
    cal->dig_P3 = (sint16)((uint16)buf[11] << 8U | (uint16)buf[10]);
    cal->dig_P4 = (sint16)((uint16)buf[13] << 8U | (uint16)buf[12]);
    cal->dig_P5 = (sint16)((uint16)buf[15] << 8U | (uint16)buf[14]);
    cal->dig_P6 = (sint16)((uint16)buf[17] << 8U | (uint16)buf[16]);
    cal->dig_P7 = (sint16)((uint16)buf[19] << 8U | (uint16)buf[18]);
    cal->dig_P8 = (sint16)((uint16)buf[21] << 8U | (uint16)buf[20]);
    cal->dig_P9 = (sint16)((uint16)buf[23] << 8U | (uint16)buf[22]);

    return BMP280_OK;
}

/*==============================================================================
 *  PRIVATE: Bosch compensation algorithm (32-bit fixed point)
 *  Temperature: tra ve degC * 100 (vd 5123 = 51.23 degC)
 *  Pressure:    tra ve Pa (vd 100590)
 *
 *  Source: BMP280 datasheet sec 8.2
 *============================================================================*/
static sint32 BMP280_CompensateTemp(BMP280_Side_t side, sint32 adc_T)
{
    sint32 var1, var2, T;
    BMP280_Calib_t *cal = &bmp_inst[side].calib;

    var1 = ((((adc_T >> 3) - ((sint32)cal->dig_T1 << 1))) * ((sint32)cal->dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((sint32)cal->dig_T1)) *
              ((adc_T >> 4) - ((sint32)cal->dig_T1))) >> 12) *
            ((sint32)cal->dig_T3)) >> 14;
    bmp_inst[side].t_fine = var1 + var2;
    T = (bmp_inst[side].t_fine * 5 + 128) >> 8;
    return T;
}

static uint32 BMP280_CompensatePress(BMP280_Side_t side, sint32 adc_P)
{
    sint32 var1, var2;
    uint32 p;
    BMP280_Calib_t *cal = &bmp_inst[side].calib;

    var1 = (((sint32)bmp_inst[side].t_fine) >> 1) - (sint32)64000;
    var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * ((sint32)cal->dig_P6);
    var2 = var2 + ((var1 * ((sint32)cal->dig_P5)) << 1);
    var2 = (var2 >> 2) + (((sint32)cal->dig_P4) << 16);
    var1 = (((cal->dig_P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) +
            ((((sint32)cal->dig_P2) * var1) >> 1)) >> 18;
    var1 = ((((32768 + var1)) * ((sint32)cal->dig_P1)) >> 15);
    if (var1 == 0) { return 0U; }    /* tranh chia 0 */
    p = (((uint32)(((sint32)1048576) - adc_P) - (var2 >> 12))) * 3125U;
    if (p < 0x80000000U)
    {
        p = (p << 1) / ((uint32)var1);
    }
    else
    {
        p = (p / (uint32)var1) * 2U;
    }
    var1 = (((sint32)cal->dig_P9) * ((sint32)(((p >> 3) * (p >> 3)) >> 13))) >> 12;
    var2 = (((sint32)(p >> 2)) * ((sint32)cal->dig_P8)) >> 13;
    p = (uint32)((sint32)p + ((var1 + var2 + cal->dig_P7) >> 4));
    return p;    /* Pa */
}

/*==============================================================================
 *  PUBLIC: CDD_BMP280_Init
 *============================================================================*/
BMP280_Status_t CDD_BMP280_Init(BMP280_Side_t side)
{
    BMP280_Status_t st;
    uint8 id = 0U;
    uint8 i;
    uint32 baseline_sum = 0U;
    BMP280_Data_t tmp;

    if ((side != BMP280_SIDE_LEFT) && (side != BMP280_SIDE_RIGHT))
    {
        return BMP280_ERROR;
    }

    bmp_inst[side].initialized = FALSE;
    bmp_inst[side].chipId      = 0U;
    bmp_inst[side].t_fine      = 0;
    bmp_inst[side].baseline_pa = 0U;

    /* Reset chip */
    (void)BMP280_WriteReg(side, BMP280_REG_RESET, BMP280_RESET_VAL);
    { volatile uint32 d = 500000U; while (d-- > 0U) {} }

    /* Doc chip ID */
    st = BMP280_ReadRegs(side, BMP280_REG_ID, &id, 1U);
    if (st != BMP280_OK) { return BMP280_ERROR; }
    bmp_inst[side].chipId = id;
    if (id != BMP280_CHIP_ID) { return BMP280_ID_MISMATCH; }

    /* Doc calibration */
    st = BMP280_ReadCalib(side);
    if (st != BMP280_OK) { return BMP280_ERROR; }

    /* Config CTRL_MEAS + CONFIG */
    st = BMP280_WriteReg(side, BMP280_REG_CTRL_MEAS, BMP280_CTRL_MEAS_VAL);
    if (st != BMP280_OK) { return BMP280_ERROR; }

    st = BMP280_WriteReg(side, BMP280_REG_CONFIG, BMP280_CONFIG_VAL);
    if (st != BMP280_OK) { return BMP280_ERROR; }

    /* Doi sensor on dinh */
    { volatile uint32 d = 1000000U; while (d-- > 0U) {} }

    bmp_inst[side].initialized = TRUE;

    /* Doc baseline pressure (trung binh 10 mau) */
    for (i = 0U; i < 10U; i++)
    {
        if (CDD_BMP280_Read(side, &tmp) == BMP280_OK)
        {
            baseline_sum += tmp.pressure_pa;
        }
        { volatile uint32 d = 100000U; while (d-- > 0U) {} }
    }
    bmp_inst[side].baseline_pa = baseline_sum / 10U;

    return BMP280_OK;
}

/*==============================================================================
 *  PUBLIC: CDD_BMP280_Read
 *============================================================================*/
BMP280_Status_t CDD_BMP280_Read(BMP280_Side_t side, BMP280_Data_t *pData)
{
    BMP280_Status_t st;
    uint8 buf[6];
    sint32 adc_P, adc_T;
    sint32 delta;

    if (pData == NULL_PTR) { return BMP280_ERROR; }
    if ((side != BMP280_SIDE_LEFT) && (side != BMP280_SIDE_RIGHT))
    {
        return BMP280_ERROR;
    }
    if (!bmp_inst[side].initialized) { return BMP280_NOT_INIT; }

    /* Burst doc 6 byte: press_MSB, press_LSB, press_XLSB, temp_MSB, temp_LSB, temp_XLSB */
    st = BMP280_ReadRegs(side, BMP280_REG_PRESS_MSB, buf, 6U);
    if (st != BMP280_OK) { return BMP280_ERROR; }

    adc_P = (sint32)(((uint32)buf[0] << 12) | ((uint32)buf[1] << 4) | ((uint32)buf[2] >> 4));
    adc_T = (sint32)(((uint32)buf[3] << 12) | ((uint32)buf[4] << 4) | ((uint32)buf[5] >> 4));

    /* Phai compensate Temp TRUOC (set t_fine), sau do Pressure */
    pData->temperature_x100 = BMP280_CompensateTemp(side, adc_T);
    pData->pressure_pa      = BMP280_CompensatePress(side, adc_P);

    /* Tinh delta + sideImpact (chi co nghia neu da co baseline) */
    if (bmp_inst[side].baseline_pa > 0U)
    {
        delta = (sint32)pData->pressure_pa - (sint32)bmp_inst[side].baseline_pa;
    }
    else
    {
        delta = 0;
    }
    pData->delta_pa   = delta;
    pData->sideImpact = (boolean)(delta > BMP280_IMPACT_DELTA_PA);

    return BMP280_OK;
}

/*==============================================================================
 *  PUBLIC: getter
 *============================================================================*/
uint8 CDD_BMP280_GetChipId(BMP280_Side_t side)
{
    if ((side != BMP280_SIDE_LEFT) && (side != BMP280_SIDE_RIGHT)) { return 0U; }
    return bmp_inst[side].chipId;
}
