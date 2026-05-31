/*==================================================================================================
 * airbag_can.h — CAN message definitions for Airbag ECU
 *==================================================================================================*/
#ifndef AIRBAG_CAN_H
#define AIRBAG_CAN_H

#include "Std_Types.h"

/* CAN IDs */
#define AIRBAG_CAN_ID_STATUS    0x300U  /* Event-driven */
#define AIRBAG_CAN_ID_SENSOR1   0x301U  /* 10ms  — Accel + Gyro status */
#define AIRBAG_CAN_ID_SENSOR2   0x302U  /* 20ms  — Pressure L/R + sideImpact + Seat + Belt */
#define AIRBAG_CAN_ID_SYSTEM    0x303U  /* 100ms — Health + DTC */
#define AIRBAG_CAN_ID_MPU_GYRO  0x304U  /* 10ms  — Gyro X/Y/Z tu MPU9250 */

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

#define AIRBAG_IDX_FRONTAL_L    0U
#define AIRBAG_IDX_FRONTAL_R    1U
#define AIRBAG_IDX_SIDE_L       2U
#define AIRBAG_IDX_SIDE_R       3U
#define AIRBAG_IDX_CURTAIN_L    4U
#define AIRBAG_IDX_CURTAIN_R    5U
#define AIRBAG_COUNT            6U

typedef struct {
    boolean  deployed[AIRBAG_COUNT];
    uint8    triggerSource;
    uint16   crashSeverity;
    uint8    safingStatus;
    uint8    deployCounter;
    uint8    systemState;
    uint8    faultCode;
    uint8    dtcActive;
    uint8    ignCycleCount;
    uint16   uptime;
} AirbagEcu_State_t;

typedef struct {
    uint16  accelX;
    uint16  accelY;
    uint16  accelZ;
    uint8   gyroStatus;

    /* BMP280 — 2 cam bien TRAI / PHAI */
    uint16  pressureLeft;       /* hPa */
    uint16  pressureRight;      /* hPa */
    uint8   sideImpactFlag;     /* bit0=LEFT impact, bit1=RIGHT impact */

    uint16  pressureSide;       /* GIU LAI cho tuong thich, KHONG dung */
    uint8   seatOccupancy;
    uint8   seatbeltStatus;
} AirbagEcu_SensorData_t;

void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState);
void AirbagCAN_Send_Sensor1(const AirbagEcu_SensorData_t *pSensor);
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor);
void AirbagCAN_Send_System(const AirbagEcu_State_t *pState);

/* 0x304 — nhan tham so TRUC TIEP, khong qua struct/getter (tranh bug compiler) */
void AirbagCAN_Send_MpuGyro(uint16 gx, uint16 gy, uint16 gz, uint8 gyroStatus);

#endif /* AIRBAG_CAN_H */
