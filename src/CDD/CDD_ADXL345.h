#ifndef CDD_ADXL345_H
#define CDD_ADXL345_H

#include "Std_Types.h"

/*==============================================================================
 * REGISTER MAP (SparkFun ADXL345 Library)
 *============================================================================*/
#define ADXL345_REG_DEVID           (0x00U)
#define ADXL345_REG_BW_RATE         (0x2CU)
#define ADXL345_REG_POWER_CTL       (0x2DU)
#define ADXL345_REG_DATA_FORMAT     (0x31U)
#define ADXL345_REG_DATAX0          (0x32U)

/*==============================================================================
 * SPI PROTOCOL BITS
 *============================================================================*/
#define ADXL345_SPI_READ            (0x80U)
#define ADXL345_SPI_MB              (0x40U)  /* multi-byte */

/*==============================================================================
 * DEVICE ID
 *============================================================================*/
#define ADXL345_DEVID               (0xE5U)

/*==============================================================================
 * SCALE: ~3.9 mg/LSB (FULL_RES mode)
 *============================================================================*/
#define ADXL345_MG_PER_LSB_NUM      (39)
#define ADXL345_MG_PER_LSB_DEN      (10)

/*==============================================================================
 * SPI CONFIG
 *============================================================================*/
#define ADXL345_SPI_CHANNEL         SpiConf_SpiChannel_SpiChannel_0
#define ADXL345_SPI_SEQUENCE        SpiConf_SpiSequence_SpiSequence_0
#define ADXL345_BUF_SIZE            (8U)

/*==============================================================================
 * STATUS
 *============================================================================*/
typedef enum {
    ADXL345_OK          = 0U,
    ADXL345_ERROR       = 1U,
    ADXL345_ID_MISMATCH = 2U,
    ADXL345_NOT_INIT    = 3U
} ADXL345_Status_t;

/*==============================================================================
 * DATA
 *============================================================================*/
typedef struct {
    sint16  ax_raw;   /* gia tri tho tu chip */
    sint16  ay_raw;
    sint16  az_raw;
    sint16  ax_mg;    /* da quy doi sang mg */
    sint16  ay_mg;
    sint16  az_mg;
} ADXL345_Data_t;

/*==============================================================================
 * PUBLIC API  (polling — khong interrupt)
 *============================================================================*/
ADXL345_Status_t CDD_ADXL345_Init(void);
ADXL345_Status_t CDD_ADXL345_Read(ADXL345_Data_t *pData);

#endif /* CDD_ADXL345_H */
