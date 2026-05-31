/**
 * @file  CDD_ADXL345.c
 * @brief Driver ADXL345 qua SPI (LPSPI0) — polling, khong interrupt
 *
 * Dua tren SparkFun ADXL345 Arduino Library:
 *   writeToSPI:  [reg & 0x3F][val]
 *   readFromSPI: [reg | 0x80][dummy...]
 *   readAccel:   burst 6 byte tu DATAX0, Little Endian
 *
 * Hardware: S32K144EVB + LPSPI0
 *   SCK=PTB2  MOSI=PTB4  MISO=PTB3  CS=PTB5
 */

#include "CDD_ADXL345.h"
#include "Spi.h"

/*==============================================================================
 * PRIVATE STATE
 *============================================================================*/
static boolean s_initialized = FALSE;

static Spi_DataBufferType s_tx[ADXL345_BUF_SIZE];
static Spi_DataBufferType s_rx[ADXL345_BUF_SIZE];

/*==============================================================================
 * PRIVATE: SPI write 1 register
 *============================================================================*/
static void WriteReg(uint8 reg, uint8 val)
{
    uint8 i;
    s_tx[0] = (Spi_DataBufferType)(reg & 0x3FU);
    s_tx[1] = (Spi_DataBufferType)val;
    for (i = 2U; i < ADXL345_BUF_SIZE; i++) { s_tx[i] = 0x00U; }
    (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_tx);
    (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
}

/*==============================================================================
 * PRIVATE: SPI read 1 register
 *============================================================================*/
static uint8 ReadReg(uint8 reg)
{
    uint8 i;
    s_tx[0] = (Spi_DataBufferType)(ADXL345_SPI_READ | (reg & 0x3FU));
    for (i = 1U; i < ADXL345_BUF_SIZE; i++) { s_tx[i] = 0x00U; }
    (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_tx);
    (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
    (void)Spi_ReadIB(ADXL345_SPI_CHANNEL, s_rx);
    return (uint8)s_rx[1];   /* s_rx[0] = dummy */
}

/*==============================================================================
 * PRIVATE: SPI burst read 6 byte (X, Y, Z) — Little Endian
 *============================================================================*/
static void ReadAccel(sint16 *pX, sint16 *pY, sint16 *pZ)
{
    uint8 i;
    s_tx[0] = (Spi_DataBufferType)(ADXL345_SPI_READ |
                                    ADXL345_SPI_MB   |
                                    (ADXL345_REG_DATAX0 & 0x3FU));
    for (i = 1U; i < ADXL345_BUF_SIZE; i++) { s_tx[i] = 0x00U; }
    (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_tx);
    (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
    (void)Spi_ReadIB(ADXL345_SPI_CHANNEL, s_rx);

    /* s_rx[0]=dummy, s_rx[1]=X_LSB, s_rx[2]=X_MSB, ... */
    *pX = (sint16)(((uint16)s_rx[2] << 8U) | (uint16)s_rx[1]);
    *pY = (sint16)(((uint16)s_rx[4] << 8U) | (uint16)s_rx[3]);
    *pZ = (sint16)(((uint16)s_rx[6] << 8U) | (uint16)s_rx[5]);
}

/*==============================================================================
 * PUBLIC: CDD_ADXL345_Init
 *
 * SparkFun powerOn(): POWER_CTL = 0 -> 16 -> 8
 *============================================================================*/
ADXL345_Status_t CDD_ADXL345_Init(void)
{
    s_initialized = FALSE;

    /* powerOn */
    WriteReg(ADXL345_REG_POWER_CTL,   0x00U);  /* wakeup */
    WriteReg(ADXL345_REG_POWER_CTL,   0x10U);  /* auto sleep */
    WriteReg(ADXL345_REG_POWER_CTL,   0x08U);  /* measure */

    /* config */
    WriteReg(ADXL345_REG_DATA_FORMAT, 0x08U);  /* FULL_RES, +-2g */
    WriteReg(ADXL345_REG_BW_RATE,     0x0AU);  /* 100Hz */

    /* verify DEVID */
    if (ReadReg(ADXL345_REG_DEVID) != ADXL345_DEVID)
    {
        return ADXL345_ID_MISMATCH;
    }

    s_initialized = TRUE;
    return ADXL345_OK;
}

/*==============================================================================
 * PUBLIC: CDD_ADXL345_Read
 *
 * Doc X,Y,Z burst, quy doi sang mg (mg = raw * 39 / 10)
 *============================================================================*/
ADXL345_Status_t CDD_ADXL345_Read(ADXL345_Data_t *pData)
{
    if (pData == NULL_PTR) { return ADXL345_ERROR;    }
    if (!s_initialized)    { return ADXL345_NOT_INIT; }

    ReadAccel(&pData->ax_raw, &pData->ay_raw, &pData->az_raw);

    pData->ax_mg = (sint16)((sint32)pData->ax_raw * ADXL345_MG_PER_LSB_NUM / ADXL345_MG_PER_LSB_DEN);
    pData->ay_mg = (sint16)((sint32)pData->ay_raw * ADXL345_MG_PER_LSB_NUM / ADXL345_MG_PER_LSB_DEN);
    pData->az_mg = (sint16)((sint32)pData->az_raw * ADXL345_MG_PER_LSB_NUM / ADXL345_MG_PER_LSB_DEN);

    return ADXL345_OK;
}
