/*==================================================================================================
 * AirbagLogic.h
 * Crash detection algorithm + state machine + injection commands.
 *==================================================================================================*/
#ifndef _AIRBAG_LOGIC_H_
#define _AIRBAG_LOGIC_H_

#include "Std_Types.h"
#include "airbag_can.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Sensor thresholds */
#define FSR402_OCCUPIED_THRESHOLD   (100U)
#define THRESHOLD_FRONTAL_MG        (1500U)
#define THRESHOLD_SIDE_MG           (1200U)
#define THRESHOLD_ROLLOVER_DPS      (50)

/* Test command IDs — CAN 0x400 (direct deploy, bypass safing) */
#define TEST_CMD_FRONTAL_DRIVER     (0x01U)
#define TEST_CMD_FRONTAL_BOTH       (0x02U)
#define TEST_CMD_SIDE_LEFT          (0x03U)
#define TEST_CMD_SIDE_RIGHT         (0x04U)
#define TEST_CMD_ROLLOVER           (0x05U)
#define TEST_CMD_RESET              (0xFFU)
#define TEST_CMD_LED_RED_ONLY       (0x10U)
#define TEST_CMD_LED_GREEN_ONLY     (0x11U)
#define TEST_CMD_LED_BLUE_ONLY      (0x12U)

/* Inject command IDs — CAN 0x401 (simulate sensor through logic) */
#define INJECT_CMD_CLEAR            (0x00U)
#define INJECT_CMD_CUSTOM_ACCEL     (0x10U)
#define INJECT_CMD_ARM_SAFING       (0x20U)
#define INJECT_CMD_DISARM_SAFING    (0x21U)
#define INJECT_CMD_FRONTAL          (0x30U)
#define INJECT_CMD_SIDE_L           (0x31U)
#define INJECT_CMD_SIDE_R           (0x32U)
#define INJECT_CMD_OCCUPANT_ON      (0x40U)
#define INJECT_CMD_OCCUPANT_OFF     (0x41U)

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize internal state and sensor data with default values.
 */
void AirbagLogic_Init(void);

/*
 * @brief  Run state machine. Evaluate crash detection vs safing.
 *         Should be called every 10ms tick.
 */
void AirbagLogic_Run(void);

/*
 * @brief  Handle test command from CAN 0x400.
 * @param  cmd  Command byte (see TEST_CMD_* macros).
 */
void AirbagLogic_ProcessTestCmd(uint8 cmd);

/*
 * @brief  Handle injection command from CAN 0x401.
 * @param  data  Pointer to 8-byte CAN payload. Must not be NULL.
 */
void AirbagLogic_ProcessInjectCmd(const uint8 *data);

/*
 * @brief  Read-only accessor for ECU state.
 * @return Pointer to internal state structure.
 */
const AirbagEcu_State_t *AirbagLogic_GetState(void);

/*
 * @brief  Read-only accessor for sensor data.
 * @return Pointer to internal sensor data structure.
 */
const AirbagEcu_SensorData_t *AirbagLogic_GetSensorData(void);

/*
 * @brief  Check if status frame must be transmitted.
 * @return TRUE if a deploy event happened since last clear.
 */
boolean AirbagLogic_IsStatusPending(void);

/*
 * @brief  Clear pending status flag after sending CAN 0x300.
 */
void AirbagLogic_ClearStatusPending(void);

/*
 * @brief  Increment uptime counter (1 unit per call, typically 1 second).
 */
void AirbagLogic_IncrementUptime(void);

/*
 * @brief  Update accelerometer + gyro status from main loop.
 *         Called after reading ADXL345 and MPU9250.
 */
void AirbagLogic_UpdateAccel(sint16 accelX, sint16 accelY, sint16 accelZ,
                             uint8 gyroStatus);

/*
 * @brief  Update pressure data from main loop.
 *         Called after reading BMP280 LEFT and RIGHT.
 */
void AirbagLogic_UpdatePressure(uint16 pressureLeft, uint16 pressureRight,
                                uint8 sideImpactFlag);

/*
 * @brief  Update seat occupancy from main loop.
 *         Called after reading FSR402 Driver and Passenger.
 */
void AirbagLogic_UpdateSeat(uint16 fsrDriver, uint16 fsrPassenger);

/*
 * @brief  Update safing switch state from main loop.
 *         TRUE = armed (inertia switch tripped).
 */
void AirbagLogic_UpdateSafing(boolean safingArmed);

/*
 * @brief  Update seatbelt status (bit0=Driver, bit1=Passenger).
 */
void AirbagLogic_UpdateSeatbelt(uint8 seatbeltStatus);

/*
 * @brief  Legacy crash notification API.
 */
void AirbagLogic_NotifyCrash(boolean crashFrontal, boolean crashSide,
                             boolean crashVertical);

#endif /* _AIRBAG_LOGIC_H_ */
