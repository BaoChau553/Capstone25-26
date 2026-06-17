/*==================================================================================================
 * CDD_MPU9250.h
 * Driver MPU-9250 / MPU-6500 over SPI (LPSPI0) - polling mode.
 *
 * Hardware:
 *   LPSPI0 shared with ADXL345
 *   PTB2=SCK PTB4=MOSI PTB3=MISO  CS=PTA15 (PCS3)
 *
 * Configuration:
 *   SPI Mode 3 (CPOL=1, CPHA=1), 1 MHz
 *   WHO_AM_I expected = 0x70 (MPU6500) or 0x71 (MPU9250)
 *   Gyro range +/-500 dps  (65.5 LSB/dps)
 *   Accel range +/-2g      (16384 LSB/g)
 *==================================================================================================*/
#ifndef _CDD_MPU9250_H_
#define _CDD_MPU9250_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Register map */
#define MPU9250_REG_SMPLRT_DIV      (0x19U)
#define MPU9250_REG_CONFIG          (0x1AU)
#define MPU9250_REG_GYRO_CONFIG     (0x1BU)
#define MPU9250_REG_ACCEL_CONFIG    (0x1CU)
#define MPU9250_REG_ACCEL_CONFIG2   (0x1DU)
#define MPU9250_REG_ACCEL_XOUT_H    (0x3BU)
#define MPU9250_REG_GYRO_XOUT_H     (0x43U)
#define MPU9250_REG_PWR_MGMT_1      (0x6BU)
#define MPU9250_REG_WHO_AM_I        (0x75U)

/* SPI read/write bit */
#define MPU9250_SPI_READ_BIT        (0x80U)
#define MPU9250_SPI_WRITE_BIT       (0x00U)

/* Config values */
#define MPU9250_DEVICE_ID_MPU6500   (0x70U)
#define MPU9250_DEVICE_ID_MPU9250   (0x71U)

#define MPU9250_SMPLRT_DIV_VAL      (0x07U)
#define MPU9250_CONFIG_VAL          (0x03U)
#define MPU9250_GYRO_CONFIG_VAL     (0x08U)
#define MPU9250_ACCEL_CONFIG_VAL    (0x00U)
#define MPU9250_PWR_MGMT_1_VAL      (0x01U)

/* Gyro scale: 65.5 LSB/dps -> use 655 (x10) for integer math */
#define MPU9250_GYRO_SCALE_X10      (655)

/* Accel scale: 16384 LSB/g */
#define MPU9250_ACCEL_SCALE_DIV     (16384)

/* Detection thresholds */
#define MPU9250_IMPACT_THR_MG       (2000)
#define MPU9250_ROLLOVER_THR_DPS    (50)

/* Return status */
typedef enum
{
    MPU9250_OK          = 0U,
    MPU9250_ERROR       = 1U,
    MPU9250_ID_MISMATCH = 2U,
    MPU9250_NOT_INIT    = 3U
} MPU9250_Status_t;

/* Sensor data */
typedef struct
{
    sint16      ax_raw;
    sint16      ay_raw;
    sint16      az_raw;
    sint16      gx_raw;
    sint16      gy_raw;
    sint16      gz_raw;
    sint16      ax_mg;
    sint16      ay_mg;
    sint16      az_mg;
    sint16      gx_dps;
    sint16      gy_dps;
    sint16      gz_dps;
    boolean     impactDetected;
    boolean     rolloverDetected;
    uint8       gyroStatus;
} MPU9250_Data_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize MPU9250: wake up, verify WHO_AM_I, configure, calibrate.
 *         Board must be STILL during calibration.
 */
MPU9250_Status_t CDD_MPU9250_Init(void);

/*
 * @brief  Burst read accel + gyro and apply calibration offsets.
 * @param  pData  Pointer to data buffer. Must not be NULL.
 */
MPU9250_Status_t CDD_MPU9250_Read(MPU9250_Data_t *pData);

/*
 * @brief  Get WHO_AM_I value read during init (for debug).
 */
uint8 CDD_MPU9250_GetWhoAmI(void);

/*
 * @brief  Get gyro status byte from last Read() call.
 */
uint8 CDD_MPU9250_GetGyroStatus(void);

#endif /* _CDD_MPU9250_H_ */
