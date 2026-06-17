/*==================================================================================================
 * CDD_ADXL345.h
 * Driver ADXL345 accelerometer over SPI (LPSPI0).
 *
 * Hardware:
 *   S32K144EVB + LPSPI0
 *   SCK=PTB2  MOSI=PTB4  MISO=PTB3  CS=PTB5 (PCS1)
 *==================================================================================================*/
#ifndef _CDD_ADXL345_H_
#define _CDD_ADXL345_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Register map */
#define ADXL345_REG_DEVID           (0x00U)
#define ADXL345_REG_BW_RATE         (0x2CU)
#define ADXL345_REG_POWER_CTL       (0x2DU)
#define ADXL345_REG_DATA_FORMAT     (0x31U)
#define ADXL345_REG_DATAX0          (0x32U)

/* SPI protocol bits */
#define ADXL345_SPI_READ            (0x80U)
#define ADXL345_SPI_MB              (0x40U)

/* Device ID expected */
#define ADXL345_DEVID               (0xE5U)

/* Scale: ~3.9 mg/LSB (FULL_RES mode) */
#define ADXL345_MG_PER_LSB_NUM      (39)
#define ADXL345_MG_PER_LSB_DEN      (10)

/* SPI config */
#define ADXL345_SPI_CHANNEL         (SpiConf_SpiChannel_SpiChannel_0)
#define ADXL345_SPI_SEQUENCE        (SpiConf_SpiSequence_SpiSequence_0)
#define ADXL345_BUF_SIZE            (8U)

/* Return status */
typedef enum
{
    ADXL345_OK          = 0U,
    ADXL345_ERROR       = 1U,
    ADXL345_ID_MISMATCH = 2U,
    ADXL345_NOT_INIT    = 3U
} ADXL345_Status_t;

/* Sensor data */
typedef struct
{
    sint16      ax_raw;
    sint16      ay_raw;
    sint16      az_raw;
    sint16      ax_mg;
    sint16      ay_mg;
    sint16      az_mg;
} ADXL345_Data_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize ADXL345 (power on, configure data format, verify DEVID).
 * @return ADXL345_OK on success, ADXL345_ID_MISMATCH if DEVID wrong.
 */
ADXL345_Status_t CDD_ADXL345_Init(void);

/*
 * @brief  Burst read X/Y/Z accel and convert to mg.
 * @param  pData  Pointer to data buffer. Must not be NULL.
 * @return ADXL345_OK on success.
 */
ADXL345_Status_t CDD_ADXL345_Read(ADXL345_Data_t *pData);

#endif /* _CDD_ADXL345_H_ */
