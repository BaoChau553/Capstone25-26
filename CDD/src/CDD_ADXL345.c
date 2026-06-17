/*==================================================================================================
 * CDD_ADXL345.c
 * Driver ADXL345 accelerometer over SPI (LPSPI0). Polling mode.
 *
 * Based on SparkFun ADXL345 Arduino Library protocol:
 *   writeToSPI:  [reg & 0x3F] [val]
 *   readFromSPI: [reg | 0x80] [dummy...]
 *   readAccel:   burst 6 bytes from DATAX0, little endian
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_ADXL345.h"
#include "Spi.h"

#define ADXL345_REG_MASK            (0x3FU)
#define ADXL345_PWR_WAKEUP          (0x00U)
#define ADXL345_PWR_AUTOSLEEP       (0x10U)
#define ADXL345_PWR_MEASURE         (0x08U)
#define ADXL345_DATA_FMT_FULL_RES   (0x08U)
#define ADXL345_BW_RATE_100HZ       (0x0AU)
#define ADXL345_MG_SCALE            (1000)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void  WriteReg(uint8 reg, uint8 val);
static uint8 ReadReg(uint8 reg);
static void  ReadAccel(sint16 *pX, sint16 *pY, sint16 *pZ);

/*******************************************************************************
 * Variables
 ******************************************************************************/

static boolean s_Initialized = FALSE;

static Spi_DataBufferType s_TxBuf[ADXL345_BUF_SIZE];
static Spi_DataBufferType s_RxBuf[ADXL345_BUF_SIZE];

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Write 1 register via SPI.
 *         Protocol: [reg & 0x3F] [val] [zeros...]
 */
static void WriteReg(uint8 reg, uint8 val)
{
    uint8 i = 0U;

    s_TxBuf[0] = (Spi_DataBufferType)(reg & ADXL345_REG_MASK);
    s_TxBuf[1] = (Spi_DataBufferType)val;

    for (i = 2U; i < ADXL345_BUF_SIZE; i++)
    {
        s_TxBuf[i] = 0x00U;
    }

    (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_TxBuf);
    (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
}

/*
 * @brief  Read 1 register via SPI.
 *         Protocol: [reg | 0x80] [dummy...] -> rx[1]
 */
static uint8 ReadReg(uint8 reg)
{
    uint8 i      = 0U;
    uint8 result = 0U;

    s_TxBuf[0] = (Spi_DataBufferType)(ADXL345_SPI_READ | (reg & ADXL345_REG_MASK));

    for (i = 1U; i < ADXL345_BUF_SIZE; i++)
    {
        s_TxBuf[i] = 0x00U;
    }

    (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_TxBuf);
    (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
    (void)Spi_ReadIB(ADXL345_SPI_CHANNEL, s_RxBuf);

    result = (uint8)s_RxBuf[1];

    return result;
}

/*
 * @brief  Burst read 6 bytes (X, Y, Z) - little endian per axis.
 *         Protocol: [reg | 0x80 | 0x40] [dummy * 6] -> rx[1..6]
 */
static void ReadAccel(sint16 *pX, sint16 *pY, sint16 *pZ)
{
    uint8 i = 0U;

    if ((pX != NULL_PTR) && (pY != NULL_PTR) && (pZ != NULL_PTR))
    {
        s_TxBuf[0] = (Spi_DataBufferType)(ADXL345_SPI_READ |
                                          ADXL345_SPI_MB   |
                                          (ADXL345_REG_DATAX0 & ADXL345_REG_MASK));

        for (i = 1U; i < ADXL345_BUF_SIZE; i++)
        {
            s_TxBuf[i] = 0x00U;
        }

        (void)Spi_WriteIB(ADXL345_SPI_CHANNEL, s_TxBuf);
        (void)Spi_SyncTransmit(ADXL345_SPI_SEQUENCE);
        (void)Spi_ReadIB(ADXL345_SPI_CHANNEL, s_RxBuf);

        /* rx[0]=dummy, rx[1]=X_LSB, rx[2]=X_MSB, ... */
        *pX = (sint16)(((uint16)s_RxBuf[2] << 8U) | (uint16)s_RxBuf[1]);
        *pY = (sint16)(((uint16)s_RxBuf[4] << 8U) | (uint16)s_RxBuf[3]);
        *pZ = (sint16)(((uint16)s_RxBuf[6] << 8U) | (uint16)s_RxBuf[5]);
    }
}

/*
 * @brief  Initialize ADXL345.
 *         SparkFun power-on sequence: 0x00 -> 0x10 -> 0x08
 */
ADXL345_Status_t CDD_ADXL345_Init(void)
{
    ADXL345_Status_t result = ADXL345_OK;
    uint8            devId  = 0U;

    s_Initialized = FALSE;

    WriteReg(ADXL345_REG_POWER_CTL,   ADXL345_PWR_WAKEUP);
    WriteReg(ADXL345_REG_POWER_CTL,   ADXL345_PWR_AUTOSLEEP);
    WriteReg(ADXL345_REG_POWER_CTL,   ADXL345_PWR_MEASURE);

    WriteReg(ADXL345_REG_DATA_FORMAT, ADXL345_DATA_FMT_FULL_RES);
    WriteReg(ADXL345_REG_BW_RATE,     ADXL345_BW_RATE_100HZ);

    devId = ReadReg(ADXL345_REG_DEVID);

    if (devId != ADXL345_DEVID)
    {
        result = ADXL345_ID_MISMATCH;
    }
    else
    {
        s_Initialized = TRUE;
        result = ADXL345_OK;
    }

    return result;
}

/*
 * @brief  Read accel X/Y/Z and convert raw to mg.
 *         mg = raw * 39 / 10
 */
ADXL345_Status_t CDD_ADXL345_Read(ADXL345_Data_t *pData)
{
    ADXL345_Status_t result = ADXL345_OK;

    if (pData == NULL_PTR)
    {
        result = ADXL345_ERROR;
    }
    else if (s_Initialized == FALSE)
    {
        result = ADXL345_NOT_INIT;
    }
    else
    {
        ReadAccel(&pData->ax_raw, &pData->ay_raw, &pData->az_raw);

        pData->ax_mg = (sint16)((sint32)pData->ax_raw * ADXL345_MG_PER_LSB_NUM
                                                     / ADXL345_MG_PER_LSB_DEN);
        pData->ay_mg = (sint16)((sint32)pData->ay_raw * ADXL345_MG_PER_LSB_NUM
                                                     / ADXL345_MG_PER_LSB_DEN);
        pData->az_mg = (sint16)((sint32)pData->az_raw * ADXL345_MG_PER_LSB_NUM
                                                     / ADXL345_MG_PER_LSB_DEN);

        result = ADXL345_OK;
    }

    return result;
}
