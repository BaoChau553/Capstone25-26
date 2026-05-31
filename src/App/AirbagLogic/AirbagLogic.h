#ifndef AIRBAG_LOGIC_H
#define AIRBAG_LOGIC_H

/*==================================================================================================
 * AirbagLogic.h
 *
 * THAY DOI SO VOI PHIEN BAN TRUOC:
 *   [1] Them block define INJECT_CMD_* cho lenh CAN 0x401
 *   [2] Them prototype AirbagLogic_ProcessInjectCmd(const uint8 *data)
 *==================================================================================================*/

#include "Std_Types.h"
#include "airbag_can.h"

/*==================================================================================================
 * Constants
 *==================================================================================================*/
#define FSR402_OCCUPIED_THRESHOLD   800U

/* Crash detection thresholds */
#define THRESHOLD_FRONTAL_MG        2000U
#define THRESHOLD_SIDE_MG           1500U
#define THRESHOLD_ROLLOVER_DPS      50

/* Test command IDs — CAN 0x400 (deploy truc tiep, khong qua safing gate) */
#define TEST_CMD_FRONTAL_DRIVER     0x01U
#define TEST_CMD_FRONTAL_BOTH       0x02U
#define TEST_CMD_SIDE_LEFT          0x03U
#define TEST_CMD_SIDE_RIGHT         0x04U
#define TEST_CMD_ROLLOVER           0x05U
#define TEST_CMD_RESET              0xFFU
#define TEST_CMD_LED_RED_ONLY       0x10U
#define TEST_CMD_LED_GREEN_ONLY     0x11U
#define TEST_CMD_LED_BLUE_ONLY      0x12U

/* [CHANGE 1] Inject command IDs — CAN 0x401 (gia lap sensor, di qua safing gate) */
#define INJECT_CMD_ARM_SAFING       0x20U   /* Gia lap safing switch armed */
#define INJECT_CMD_DISARM_SAFING    0x21U   /* Gia lap safing switch safe  */
#define INJECT_CMD_FRONTAL          0x30U   /* Inject accelX = 2500mg      */
#define INJECT_CMD_SIDE_L           0x31U   /* Inject accelY = 1800mg + sideFlag=L */
#define INJECT_CMD_SIDE_R           0x32U   /* Inject accelY = 1800mg + sideFlag=R */
#define INJECT_CMD_CUSTOM_ACCEL     0x10U   /* data[1..4]: accelX, accelY big-endian */
#define INJECT_CMD_CLEAR            0x00U   /* Xoa tat ca inject           */

/*==================================================================================================
 * Public API
 *==================================================================================================*/
void AirbagLogic_Init(void);
void AirbagLogic_Run(void);
void AirbagLogic_ProcessTestCmd(uint8 cmd);

/* [CHANGE 2] Ham moi xu ly lenh inject tu CAN 0x401 */
void AirbagLogic_ProcessInjectCmd(const uint8 *data);

const AirbagEcu_State_t*      AirbagLogic_GetState(void);
const AirbagEcu_SensorData_t* AirbagLogic_GetSensorData(void);
boolean                        AirbagLogic_IsStatusPending(void);
void                           AirbagLogic_ClearStatusPending(void);
void                           AirbagLogic_IncrementUptime(void);

/* Sensor updates tu main.c */
void AirbagLogic_UpdateAccel(uint16 accelX, uint16 accelY, uint16 accelZ, uint8 gyroStatus);
void AirbagLogic_UpdatePressure(uint16 pressureLeft, uint16 pressureRight, uint8 sideImpactFlag);
void AirbagLogic_UpdateSeat(uint16 fsrDriver, uint16 fsrPassenger);
void AirbagLogic_UpdateSafing(boolean safingArmed);

/* Legacy */
void AirbagLogic_NotifyCrash(boolean crashFrontal, boolean crashSide, boolean crashVertical);

#endif /* AIRBAG_LOGIC_H */
