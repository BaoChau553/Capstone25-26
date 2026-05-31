/**
 * @file    CDD_MPU9250.c
 * @brief   MPU-9250 / MPU-6500 SPI driver tren S32K144
 *
 * Dung AUTOSAR Spi:
 *   - Spi_WriteIB(channel, txBuf)   ghi buffer TX vao channel
 *   - Spi_ReadIB(channel, rxBuf)    doc buffer RX sau khi transfer xong
 *   - Spi_SyncTransmit(sequence)    chay sequence dong bo (CS toggle tu dong)
 *
 * Tren transcript da xac dinh:
 *   SpiChannel_1, SpiJob_1, SpiSequence_1, SpiExternalDevice_1
 *   PCS3 = PTA15 = CS MPU9250
 *
 * Macro ten thuc te tu Spi_Cfg.h: SpiConf_SpiSequence_SpiSequence_1
 *                                 SpiConf_SpiChannel_SpiChannel_1
 * (Neu khac, doi 2 macro o dau file)
 */

#include "CDD_MPU9250.h"
#include "Spi.h"

/*==============================================================================
 *  MACRO TEN CHANNEL/SEQUENCE — co the can doi neu config name khac
 *============================================================================*/
#define MPU9250_SPI_CHANNEL     SpiConf_SpiChannel_SpiChannel_1
#define MPU9250_SPI_SEQUENCE    SpiConf_SpiSequence_SpiSequence_1

/*==============================================================================
 *  PRIVATE STATE
 *============================================================================*/
static boolean mpu_initialized = FALSE;
static uint8   mpu_gyroStatus  = 0x00U;
static uint8   mpu_whoAmI      = 0x00U;
static sint16  mpu_gx_offset   = 0;
static sint16  mpu_gy_offset   = 0;
static sint16  mpu_gz_offset   = 0;

#define MPU9250_DATA_BUF_SIZE   (14U)
#define MPU9250_CALIB_SAMPLES   (50U)

/*==============================================================================
 *  PRIVATE: Spi sync transfer
 *  Note: 1 transaction = N byte (txBuf len = rxBuf len)
 *        Byte dau tien la dia chi register (bit 7 = read/write)
 *        Cac byte sau la data (write) hoac dummy 0x00 (read)
 *============================================================================*/
static MPU9250_Status_t MPU9250_Transfer(const uint8 *txBuf, uint8 *rxBuf, uint16 len)
{
    Std_ReturnType ret;

    /* Ghi buffer TX vao SPI internal buffer */
    ret = Spi_WriteIB(MPU9250_SPI_CHANNEL, txBuf);
    if (ret != E_OK) { return MPU9250_ERROR; }

    /* Thuc thi sequence (CS toggle tu dong) */
    ret = Spi_SyncTransmit(MPU9250_SPI_SEQUENCE);
    if (ret != E_OK) { return MPU9250_ERROR; }

    /* Doc buffer RX neu can */
    if (rxBuf != NULL_PTR)
    {
        ret = Spi_ReadIB(MPU9250_SPI_CHANNEL, rxBuf);
        if (ret != E_OK) { return MPU9250_ERROR; }
    }

    (void)len;
    return MPU9250_OK;
}

/*==============================================================================
 *  PRIVATE: Ghi 1 register
 *  Protocol: [reg (bit7=0)] [val]
 *============================================================================*/
static MPU9250_Status_t MPU9250_WriteReg(uint8 reg, uint8 val)
{
    uint8 tx[2];
    tx[0] = reg & 0x7FU;        /* bit7 = 0 = WRITE */
    tx[1] = val;
    return MPU9250_Transfer(tx, NULL_PTR, 2U);
}

/*==============================================================================
 *  PRIVATE: Doc N register lien tiep (burst)
 *  Protocol: [reg | 0x80] [dummy * N] -> rxBuf[1..N]
 *============================================================================*/
static MPU9250_Status_t MPU9250_ReadRegs(uint8 reg, uint8 *pOut, uint8 len)
{
    uint8 tx[16];
    uint8 rx[16];
    MPU9250_Status_t st;
    uint8 i;

    if ((pOut == NULL_PTR) || (len == 0U) || (len > 15U)) { return MPU9250_ERROR; }

    tx[0] = reg | MPU9250_SPI_READ_BIT;   /* bit7 = 1 = READ */
    for (i = 1U; i <= len; i++) { tx[i] = 0x00U; }   /* dummy */

    st = MPU9250_Transfer(tx, rx, (uint16)(len + 1U));
    if (st != MPU9250_OK) { return st; }

    /* rx[0] la dummy (luc gui addr); rx[1..len] la data */
    for (i = 0U; i < len; i++)
    {
        pOut[i] = rx[i + 1U];
    }
    return MPU9250_OK;
}

/*==============================================================================
 *  PRIVATE: Ghep 2 byte big-endian thanh sint16
 *============================================================================*/
static sint16 MPU9250_CombineBytes(uint8 high, uint8 low)
{
    return (sint16)(((uint16)high << 8U) | (uint16)low);
}

/*==============================================================================
 *  PRIVATE: Calibrate gyro (board nam yen)
 *============================================================================*/
static void MPU9250_CalibrateGyro(void)
{
    sint32 gx_sum = 0, gy_sum = 0, gz_sum = 0;
    uint8  buf[14];
    uint8  i;

    for (i = 0U; i < MPU9250_CALIB_SAMPLES; i++)
    {
        (void)MPU9250_ReadRegs(MPU9250_REG_ACCEL_XOUT_H, buf, MPU9250_DATA_BUF_SIZE);
        gx_sum += (sint32)MPU9250_CombineBytes(buf[8],  buf[9]);
        gy_sum += (sint32)MPU9250_CombineBytes(buf[10], buf[11]);
        gz_sum += (sint32)MPU9250_CombineBytes(buf[12], buf[13]);

        { volatile uint32 dw = 5000U; while (dw-- > 0U) {} }
    }

    mpu_gx_offset = (sint16)(gx_sum / (sint32)MPU9250_CALIB_SAMPLES);
    mpu_gy_offset = (sint16)(gy_sum / (sint32)MPU9250_CALIB_SAMPLES);
    mpu_gz_offset = (sint16)(gz_sum / (sint32)MPU9250_CALIB_SAMPLES);
}

/*==============================================================================
 *  PUBLIC: CDD_MPU9250_Init
 *============================================================================*/
MPU9250_Status_t CDD_MPU9250_Init(void)
{
    MPU9250_Status_t status;
    uint8 whoAmI = 0U;

    mpu_initialized = FALSE;
    mpu_gyroStatus  = 0x00U;
    mpu_whoAmI      = 0x00U;
    mpu_gx_offset   = 0;
    mpu_gy_offset   = 0;
    mpu_gz_offset   = 0;

    /* Buoc 1: Wake up — PWR_MGMT_1 = 0 (clear sleep) */
    status = MPU9250_WriteReg(MPU9250_REG_PWR_MGMT_1, 0x00U);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    /* Delay chip on dinh */
    { volatile uint32 d1 = 1000000U; while (d1-- > 0U) {} }

    /* Buoc 2: Verify WHO_AM_I */
    status = MPU9250_ReadRegs(MPU9250_REG_WHO_AM_I, &whoAmI, 1U);
    if (status != MPU9250_OK)             { return MPU9250_ERROR;       }
    mpu_whoAmI = whoAmI;
    if ((whoAmI != MPU9250_DEVICE_ID_MPU6500) &&
        (whoAmI != MPU9250_DEVICE_ID_MPU9250))
    {
        return MPU9250_ID_MISMATCH;
    }

    /* Buoc 3-5: Config */
    status = MPU9250_WriteReg(MPU9250_REG_SMPLRT_DIV,    MPU9250_SMPLRT_DIV_VAL);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    status = MPU9250_WriteReg(MPU9250_REG_CONFIG,        MPU9250_CONFIG_VAL);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    status = MPU9250_WriteReg(MPU9250_REG_GYRO_CONFIG,   MPU9250_GYRO_CONFIG_VAL);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    status = MPU9250_WriteReg(MPU9250_REG_ACCEL_CONFIG,  MPU9250_ACCEL_CONFIG_VAL);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    status = MPU9250_WriteReg(MPU9250_REG_PWR_MGMT_1,    MPU9250_PWR_MGMT_1_VAL);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    { volatile uint32 d2 = 500000U; while (d2-- > 0U) {} }

    /* Buoc 6: Calibrate gyro — board phai NAM YEN */
    MPU9250_CalibrateGyro();

    mpu_initialized = TRUE;
    return MPU9250_OK;
}

/*==============================================================================
 *  PUBLIC: CDD_MPU9250_Read
 *  Burst read 14 byte tu ACCEL_XOUT_H (0x3B):
 *    [0..5]   Accel X, Y, Z
 *    [6..7]   Temp (bo qua)
 *    [8..13]  Gyro X, Y, Z
 *============================================================================*/
MPU9250_Status_t CDD_MPU9250_Read(MPU9250_Data_t *pData)
{
    MPU9250_Status_t status;
    sint16 ax_abs, ay_abs, az_abs, gz_abs;
    uint8 buf[16];

    if (pData == NULL_PTR) { return MPU9250_ERROR;    }
    if (!mpu_initialized)  { return MPU9250_NOT_INIT; }

    status = MPU9250_ReadRegs(MPU9250_REG_ACCEL_XOUT_H, buf, MPU9250_DATA_BUF_SIZE);
    if (status != MPU9250_OK) { return MPU9250_ERROR; }

    pData->ax_raw = MPU9250_CombineBytes(buf[0], buf[1]);
    pData->ay_raw = MPU9250_CombineBytes(buf[2], buf[3]);
    pData->az_raw = MPU9250_CombineBytes(buf[4], buf[5]);

    pData->gx_raw = MPU9250_CombineBytes(buf[8],  buf[9])  - mpu_gx_offset;
    pData->gy_raw = MPU9250_CombineBytes(buf[10], buf[11]) - mpu_gy_offset;
    pData->gz_raw = MPU9250_CombineBytes(buf[12], buf[13]) - mpu_gz_offset;

    pData->ax_mg = (sint16)((sint32)pData->ax_raw * 1000 / MPU9250_ACCEL_SCALE_DIV);
    pData->ay_mg = (sint16)((sint32)pData->ay_raw * 1000 / MPU9250_ACCEL_SCALE_DIV);
    pData->az_mg = (sint16)((sint32)pData->az_raw * 1000 / MPU9250_ACCEL_SCALE_DIV);

    /* gyro dps = raw * 10 / 655  (vi MPU9250_GYRO_SCALE_X10 = 655) */
    pData->gx_dps = (sint16)((sint32)pData->gx_raw * 10 / MPU9250_GYRO_SCALE_X10);
    pData->gy_dps = (sint16)((sint32)pData->gy_raw * 10 / MPU9250_GYRO_SCALE_X10);
    pData->gz_dps = (sint16)((sint32)pData->gz_raw * 10 / MPU9250_GYRO_SCALE_X10);

    ax_abs = (pData->ax_mg < 0) ? (sint16)(-pData->ax_mg) : pData->ax_mg;
    ay_abs = (pData->ay_mg < 0) ? (sint16)(-pData->ay_mg) : pData->ay_mg;
    az_abs = (pData->az_mg < 0) ? (sint16)(-pData->az_mg) : pData->az_mg;
    pData->impactDetected = (boolean)((ax_abs > MPU9250_IMPACT_THR_MG) ||
                                       (ay_abs > MPU9250_IMPACT_THR_MG) ||
                                       (az_abs > MPU9250_IMPACT_THR_MG));

    gz_abs = (pData->gz_dps < 0) ? (sint16)(-pData->gz_dps) : pData->gz_dps;
    pData->rolloverDetected = (boolean)(gz_abs > MPU9250_ROLLOVER_THR_DPS);

    pData->gyroStatus = 0x00U;
    if (pData->impactDetected)   { pData->gyroStatus |= 0x01U; }
    if (pData->rolloverDetected) { pData->gyroStatus |= 0x02U; }

    mpu_gyroStatus = pData->gyroStatus;
    return MPU9250_OK;
}

/*==============================================================================
 *  PUBLIC: getters
 *============================================================================*/
uint8 CDD_MPU9250_GetWhoAmI(void)
{
    return mpu_whoAmI;
}

uint8 CDD_MPU9250_GetGyroStatus(void)
{
    return mpu_gyroStatus;
}
