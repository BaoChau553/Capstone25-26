/**
 * @file    CDD_BMP280.h
 * @brief   Complex Device Driver — BMP280 (x2) tren S32K144 SPI Mode 3
 *
 * Phan cung:
 *   - LPSPI0 chia se voi ADXL345 va MPU9250
 *     PTB2 = SCK, PTB4 = MOSI, PTB3 = MISO
 *   - BMP_LEFT:  CS = PTB0 (LPSPI0_PCS0)
 *   - BMP_RIGHT: CS = PTE6 (LPSPI0_PCS2)
 *
 * Cau hinh BMP280:
 *   - Bit 7 = 1 -> READ, bit 7 = 0 -> WRITE
 *   - SPI Mode 3 (CPOL=1, CPHA=1) - tuong thich Mode 0 chip
 *   - Baudrate 1 MHz
 *   - Chip ID expected = 0x58
 *
 * Side impact detection:
 *   - Doc baseline pressure luc Init (board nam yen)
 *   - delta = current_pressure - baseline
 *   - sideImpact = (delta > BMP280_IMPACT_DELTA_PA)
 *   - Mo phong: thoi manh vao cam bien -> ap suat tang -> trigger
 */
#ifndef CDD_BMP280_H
#define CDD_BMP280_H

#include "Std_Types.h"

/*==============================================================================
 *  REGISTER MAP
 *============================================================================*/
#define BMP280_REG_CALIB_00         0x88U   /* 24 byte calibration */
#define BMP280_REG_ID               0xD0U   /* = 0x58 */
#define BMP280_REG_RESET            0xE0U
#define BMP280_REG_STATUS           0xF3U
#define BMP280_REG_CTRL_MEAS        0xF4U
#define BMP280_REG_CONFIG           0xF5U
#define BMP280_REG_PRESS_MSB        0xF7U   /* 3 byte press, 3 byte temp */
#define BMP280_REG_TEMP_MSB         0xFAU

/*==============================================================================
 *  SPI READ/WRITE BIT
 *============================================================================*/
#define BMP280_SPI_READ_BIT         0x80U
#define BMP280_SPI_WRITE_BIT        0x00U

/*==============================================================================
 *  CONFIG VALUES
 *============================================================================*/
#define BMP280_CHIP_ID              0x58U

/* CTRL_MEAS (0xF4):
 *   osrs_t[7:5] = 010 = x2 oversampling
 *   osrs_p[4:2] = 101 = x16 oversampling
 *   mode[1:0]   = 11  = normal mode
 * Value = 0x57 */
#define BMP280_CTRL_MEAS_VAL        0x57U

/* CONFIG (0xF5):
 *   t_sb[7:5]    = 000 = 0.5 ms standby
 *   filter[4:2]  = 100 = filter coeff 16
 *   spi3w_en[0]  = 0   = 4-wire SPI
 * Value = 0x10 */
#define BMP280_CONFIG_VAL           0x00U

#define BMP280_RESET_VAL            0xB6U

/* Side impact threshold (Pa) */
#define BMP280_IMPACT_DELTA_PA      100     /* 1 hPa = 0.1 kPa */

/*==============================================================================
 *  TYPES
 *============================================================================*/
typedef enum {
    BMP280_SIDE_LEFT  = 0,
    BMP280_SIDE_RIGHT = 1
} BMP280_Side_t;

typedef enum {
    BMP280_OK = 0,
    BMP280_ERROR,
    BMP280_ID_MISMATCH,
    BMP280_NOT_INIT
} BMP280_Status_t;

/* Compensation parameters (factory, 24 byte) */
typedef struct {
    uint16  dig_T1;
    sint16  dig_T2;
    sint16  dig_T3;
    uint16  dig_P1;
    sint16  dig_P2;
    sint16  dig_P3;
    sint16  dig_P4;
    sint16  dig_P5;
    sint16  dig_P6;
    sint16  dig_P7;
    sint16  dig_P8;
    sint16  dig_P9;
} BMP280_Calib_t;

typedef struct {
    sint32   temperature_x100;    /* deg C * 100 (vd 2350 = 23.50 degC) */
    uint32   pressure_pa;         /* Pa (vd 101325) */
    sint32   delta_pa;            /* pressure_pa - baseline_pa */
    boolean  sideImpact;          /* delta > nguong */
} BMP280_Data_t;

/*==============================================================================
 *  PUBLIC API
 *============================================================================*/
BMP280_Status_t CDD_BMP280_Init(BMP280_Side_t side);
BMP280_Status_t CDD_BMP280_Read(BMP280_Side_t side, BMP280_Data_t *pData);
uint8           CDD_BMP280_GetChipId(BMP280_Side_t side);

#endif /* CDD_BMP280_H */
