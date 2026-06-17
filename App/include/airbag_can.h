/*==================================================================================================
 * airbag_can.h
 * CAN message definitions for Airbag ECU
 *==================================================================================================*/
#ifndef _AIRBAG_CAN_H_
#define _AIRBAG_CAN_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* CAN IDs */
#define AIRBAG_CAN_ID_STATUS        (0x300U)
#define AIRBAG_CAN_ID_SENSOR1       (0x301U)
#define AIRBAG_CAN_ID_SENSOR2       (0x302U)
#define AIRBAG_CAN_ID_SYSTEM        (0x303U)
#define AIRBAG_CAN_ID_MPU_GYRO      (0x304U)

/* Trigger source values */
#define AIRBAG_TRIGGER_NONE         (0x00U)
#define AIRBAG_TRIGGER_FRONTAL      (0x01U)
#define AIRBAG_TRIGGER_SIDE         (0x02U)
#define AIRBAG_TRIGGER_ROLLOVER     (0x03U)
#define AIRBAG_TRIGGER_MULTI        (0x04U)

/* System state values */
#define AIRBAG_STATE_NORMAL         (0x00U)
#define AIRBAG_STATE_WARNING        (0x01U)
#define AIRBAG_STATE_FAULT          (0x02U)
#define AIRBAG_STATE_POSTCRASH      (0x03U)

/* Fault codes */
#define AIRBAG_FAULT_NONE           (0x00U)
#define AIRBAG_FAULT_ADXL345        (0x01U)
#define AIRBAG_FAULT_MPU6050        (0x02U)
#define AIRBAG_FAULT_BMP280         (0x03U)
#define AIRBAG_FAULT_SAFING         (0x04U)
#define AIRBAG_FAULT_CIRCUIT        (0x05U)

/* Airbag indices */
#define AIRBAG_IDX_FRONTAL_L        (0U)
#define AIRBAG_IDX_FRONTAL_R        (1U)
#define AIRBAG_IDX_SIDE_L           (2U)
#define AIRBAG_IDX_SIDE_R           (3U)
#define AIRBAG_IDX_CURTAIN_L        (4U)
#define AIRBAG_IDX_CURTAIN_R        (5U)
#define AIRBAG_COUNT                (6U)

/* ECU state structure */
typedef struct
{
    boolean     deployed[AIRBAG_COUNT];
    uint8       triggerSource;
    uint16      crashSeverity;
    uint8       safingStatus;
    uint8       deployCounter;
    uint8       systemState;
    uint8       faultCode;
    uint8       dtcActive;
    uint8       ignCycleCount;
    uint16      uptime;
} AirbagEcu_State_t;

/*
 * Sensor data structure
 *   accelX/Y/Z: sint16 (signed) — ADXL345 may return negative values.
 *   0x301 will pack absolute value to avoid display issue on tools.
 *   Internal CrashDetect uses ABS to compare with thresholds.
 */
typedef struct
{
    sint16      accelX;
    sint16      accelY;
    sint16      accelZ;
    uint8       gyroStatus;
    uint16      pressureLeft;
    uint16      pressureRight;
    uint8       sideImpactFlag;
    uint16      pressureSide;
    uint8       seatOccupancy;
    uint8       seatbeltStatus;
} AirbagEcu_SensorData_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Send 0x300 STATUS frame (event-driven on deploy).
 * @param  pState  Pointer to ECU state. Must not be NULL.
 */
void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState);

/*
 * @brief  Send 0x301 SENSOR1 frame (10ms) — absolute accel + gyroStatus.
 * @param  pSensor  Pointer to sensor data. Must not be NULL.
 */
void AirbagCAN_Send_Sensor1(const AirbagEcu_SensorData_t *pSensor);

/*
 * @brief  Send 0x302 SENSOR2 frame (20ms) — pressure + seat + belt.
 * @param  pSensor  Pointer to sensor data. Must not be NULL.
 */
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor);

/*
 * @brief  Send 0x303 SYSTEM frame (100ms) — health + DTC + uptime.
 * @param  pState  Pointer to ECU state. Must not be NULL.
 */
void AirbagCAN_Send_System(const AirbagEcu_State_t *pState);

/*
 * @brief  Send 0x304 MPU GYRO frame (10ms) — signed gyro X/Y/Z.
 * @param  gx          Gyro X in dps (signed).
 * @param  gy          Gyro Y in dps (signed).
 * @param  gz          Gyro Z in dps (signed).
 * @param  gyroStatus  Status byte (bit0=impact, bit1=rollover).
 */
void AirbagCAN_Send_MpuGyro(sint16 gx, sint16 gy, sint16 gz, uint8 gyroStatus);

#endif /* _AIRBAG_CAN_H_ */
