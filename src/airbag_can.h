/*==================================================================================================
 * airbag_can.h — CAN message definitions for Airbag ECU
 *==================================================================================================*/
#ifndef AIRBAG_CAN_H
#define AIRBAG_CAN_H

#include "Std_Types.h"

/* CAN IDs */
#define AIRBAG_CAN_ID_STATUS    0x300U  /* Event-driven */
#define AIRBAG_CAN_ID_SENSOR1   0x301U  /* 10ms  — Accel + Gyro */
#define AIRBAG_CAN_ID_SENSOR2   0x302U  /* 20ms  — Pressure + Seat + Belt */
#define AIRBAG_CAN_ID_SYSTEM    0x303U  /* 100ms — Health + DTC */

/* Trigger source values (Byte 2 of 0x300) */
#define AIRBAG_TRIGGER_NONE     0x00U
#define AIRBAG_TRIGGER_FRONTAL  0x01U
#define AIRBAG_TRIGGER_SIDE     0x02U
#define AIRBAG_TRIGGER_ROLLOVER 0x03U
#define AIRBAG_TRIGGER_MULTI    0x04U

/* System state values (Byte 0 of 0x303) */
#define AIRBAG_STATE_NORMAL     0x00U
#define AIRBAG_STATE_WARNING    0x01U
#define AIRBAG_STATE_FAULT      0x02U
#define AIRBAG_STATE_POSTCRASH  0x03U

/* Fault codes (Byte 1 of 0x303) */
#define AIRBAG_FAULT_NONE       0x00U
#define AIRBAG_FAULT_ADXL345    0x01U
#define AIRBAG_FAULT_MPU6050    0x02U
#define AIRBAG_FAULT_BMP280     0x03U
#define AIRBAG_FAULT_SAFING     0x04U
#define AIRBAG_FAULT_CIRCUIT    0x05U

/*
 * Airbag index mapping (dùng cho deployFlags, readyFlags)
 *   bit 0 = Frontal Left
 *   bit 1 = Frontal Right
 *   bit 2 = Side Left
 *   bit 3 = Side Right
 *   bit 4 = Curtain Left
 *   bit 5 = Curtain Right
 *   bit 7 = Any deployed (OR of bit 0-5)
 */
#define AIRBAG_IDX_FRONTAL_L    0U
#define AIRBAG_IDX_FRONTAL_R    1U
#define AIRBAG_IDX_SIDE_L       2U
#define AIRBAG_IDX_SIDE_R       3U
#define AIRBAG_IDX_CURTAIN_L    4U
#define AIRBAG_IDX_CURTAIN_R    5U
#define AIRBAG_COUNT            6U

/* Global ECU state — populated bởi App layer */
typedef struct {
    boolean  deployed[AIRBAG_COUNT];  /* Deployment status per airbag */
    uint8    triggerSource;           /* AIRBAG_TRIGGER_xxx */
    uint16   crashSeverity;           /* 0–1000 scale */
    uint8    safingStatus;            /* bit0=safing1, bit1=safing2 */
    uint8    deployCounter;           /* Tổng số lần nổ */
    uint8    systemState;             /* AIRBAG_STATE_xxx */
    uint8    faultCode;               /* AIRBAG_FAULT_xxx */
    uint8    dtcActive;               /* Bitmask DTC đang active */
    uint8    ignCycleCount;           /* Số lần bật xe */
    uint16   uptime;                  /* Giây kể từ khi bật nguồn */
} AirbagEcu_State_t;

/* Sensor data — populated bởi CDD layer */
typedef struct {
    uint16   accelX;          /* mg — từ CDD_ADXL345 */
    uint16   accelY;
    uint16   accelZ;
    uint8   gyroStatus;      /* bit0=impact, bit1=rollover — từ CDD_MPU6050 */
    uint16  pressureSide;    /* hPa scaled — từ CDD_BMP280 */
    uint8   seatOccupancy;   /* bit0=driver, bit1=passenger — DIO/ADC */
    uint8   seatbeltStatus;  /* bit0=driver, bit1=passenger — DIO */
} AirbagEcu_SensorData_t;

void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState);
void AirbagCAN_Send_Sensor1(const AirbagEcu_SensorData_t *pSensor);
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor);
void AirbagCAN_Send_System(const AirbagEcu_State_t *pState);

#endif /* AIRBAG_CAN_H */
