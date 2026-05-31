/**
 * @file    CDD_MPU9250.h
 * @brief   Complex Device Driver — MPU-9250 / MPU-6500 tren S32K144 (SPI)
 *
 * Phan cung:
 *   - LPSPI0 chia se voi ADXL345
 *     PTB2 = SCK, PTB4 = MOSI, PTB3 = MISO
 *   - CS rieng: PTA15 = LPSPI0_PCS3 (hardware CS, AUTOSAR Spi auto-toggle)
 *
 * Cau hinh:
 *   - SPI Mode 0 (CPOL=0, CPHA=0)
 *   - Baudrate 1 MHz
 *   - WHO_AM_I expected = 0x70 (MPU6500) hoac 0x71 (MPU9250)
 *   - Gyro range ±500 dps, 65.5 LSB/dps
 *   - Accel range ±2g, 16384 LSB/g
 */
#ifndef CDD_MPU9250_H
#define CDD_MPU9250_H

#include "Std_Types.h"

/*==============================================================================
 *  REGISTER MAP
 *============================================================================*/
#define MPU9250_REG_SMPLRT_DIV      0x19U
#define MPU9250_REG_CONFIG          0x1AU
#define MPU9250_REG_GYRO_CONFIG     0x1BU
#define MPU9250_REG_ACCEL_CONFIG    0x1CU
#define MPU9250_REG_ACCEL_CONFIG2   0x1DU
#define MPU9250_REG_ACCEL_XOUT_H    0x3BU
#define MPU9250_REG_GYRO_XOUT_H     0x43U
#define MPU9250_REG_PWR_MGMT_1      0x6BU
#define MPU9250_REG_WHO_AM_I        0x75U

/*==============================================================================
 *  SPI READ/WRITE BIT
 *============================================================================*/
#define MPU9250_SPI_READ_BIT        0x80U   /* OR voi addr de doc */
#define MPU9250_SPI_WRITE_BIT       0x00U   /* AND voi addr de ghi */

/*==============================================================================
 *  CONFIG VALUES
 *============================================================================*/
#define MPU9250_DEVICE_ID_MPU6500   0x70U
#define MPU9250_DEVICE_ID_MPU9250   0x71U

#define MPU9250_SMPLRT_DIV_VAL      0x07U   /* 1kHz / (1+7) = 125Hz */
#define MPU9250_CONFIG_VAL          0x03U   /* DLPF cfg 3, ~41Hz */
#define MPU9250_GYRO_CONFIG_VAL     0x08U   /* ±500 dps */
#define MPU9250_ACCEL_CONFIG_VAL    0x00U   /* ±2g */
#define MPU9250_PWR_MGMT_1_VAL      0x01U   /* PLL with X gyro reference */

/* Gyro scale: GYRO_CONFIG=0x08 -> ±500 dps -> 65.5 LSB/dps
 * Dung 655 (x10) de tinh integer, sau chia 10
 * Vd: raw=1310 -> 1310 * 10 / 655 = 20 dps */
#define MPU9250_GYRO_SCALE_X10      655

/* Accel scale: ACCEL_CONFIG=0x00 -> ±2g -> 16384 LSB/g */
#define MPU9250_ACCEL_SCALE_DIV     16384

/* Threshold */
#define MPU9250_IMPACT_THR_MG       2000        /* 2g */
#define MPU9250_ROLLOVER_THR_DPS    50          /* 50 dps */

/*==============================================================================
 *  TYPE
 *============================================================================*/
typedef enum {
    MPU9250_OK = 0,
    MPU9250_ERROR,
    MPU9250_ID_MISMATCH,
    MPU9250_NOT_INIT
} MPU9250_Status_t;

typedef struct {
    sint16  ax_raw,  ay_raw,  az_raw;
    sint16  gx_raw,  gy_raw,  gz_raw;
    sint16  ax_mg,   ay_mg,   az_mg;
    sint16  gx_dps,  gy_dps,  gz_dps;
    boolean impactDetected;
    boolean rolloverDetected;
    uint8   gyroStatus;             /* bit0=impact, bit1=rollover */
} MPU9250_Data_t;

/*==============================================================================
 *  PUBLIC API
 *============================================================================*/
MPU9250_Status_t CDD_MPU9250_Init(void);
MPU9250_Status_t CDD_MPU9250_Read(MPU9250_Data_t *pData);
uint8            CDD_MPU9250_GetWhoAmI(void);
uint8            CDD_MPU9250_GetGyroStatus(void);

#endif /* CDD_MPU9250_H */
