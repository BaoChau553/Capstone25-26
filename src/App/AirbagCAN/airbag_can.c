/*==================================================================================================
 * airbag_can.c — CAN message packing and transmission
 *==================================================================================================*/
#include "airbag_can.h"
#include "Can_43_FLEXCAN.h"
#include "SchM_Can_43_FLEXCAN.h"
#include "CDD_Uart.h"
#include <string.h>

#define TX_HW_OBJECT    Can_43_FLEXCANConf_CanHardwareObject_CanHardwareObject_1
#define TX_TIMEOUT      2000U
#define UART_CHANNEL    0U

extern volatile boolean CanIf_bTxFlag;

/*--------------------------------------------------------------------------------------------------
 * Internal utilities
 *--------------------------------------------------------------------------------------------------*/
static uint8 Checksum_XOR(const uint8 *pData, uint8 len)
{
    uint8 cs = 0U, i;
    for (i = 0U; i < len; i++) { cs ^= pData[i]; }
    return cs;
}

static void UART_Log(const char *str)
{
    (void)str;
    return;
}

static void AppendHex8(char *buf, uint8 val)
{
    const char h[] = "0123456789ABCDEF";
    uint32 len = (uint32)strlen(buf);
    buf[len]   = h[(val >> 4U) & 0x0FU];
    buf[len+1] = h[val & 0x0FU];
    buf[len+2] = ' ';
    buf[len+3] = '\0';
}

static Std_ReturnType CAN_Write(Can_IdType id, const uint8 *pData, uint8 dlc)
{
    Can_PduType pdu;
    uint32 timeout = TX_TIMEOUT;

    pdu.id          = id;
    pdu.swPduHandle = 0U;
    pdu.length      = dlc;
    pdu.sdu         = (uint8 *)pData;

    CanIf_bTxFlag = FALSE;
    if (E_OK != Can_43_FLEXCAN_Write(TX_HW_OBJECT, &pdu))
    {
        return E_NOT_OK;
    }
    while ((CanIf_bTxFlag == FALSE) && (timeout > 0U))
    {
        Can_43_FLEXCAN_MainFunction_Write();
        timeout--;
    }
    return (CanIf_bTxFlag == TRUE) ? E_OK : E_NOT_OK;
}

/*--------------------------------------------------------------------------------------------------
 * 0x300 — STATUS (event-driven)
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState)
{
    uint8 buf[8];
    uint8 i;
    char  log[64] = "[0x300] deploy=0x";

    buf[0] = 0U;
    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (pState->deployed[i] == TRUE) { buf[0] |= (uint8)(1U << i); }
    }
    if (buf[0] != 0U) { buf[0] |= 0x80U; }

    buf[1] = 0U;
    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (pState->deployed[i] == FALSE) { buf[1] |= (uint8)(1U << i); }
    }

    buf[2] = pState->triggerSource;
    buf[3] = pState->safingStatus;
    buf[4] = (uint8)((pState->crashSeverity >> 8U) & 0xFFU);
    buf[5] = (uint8)(pState->crashSeverity & 0xFFU);
    buf[6] = pState->deployCounter;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_STATUS, buf, 8U);

    AppendHex8(log, buf[0]);
    strcat(log, "sev=0x");
    AppendHex8(log, buf[4]);
    AppendHex8(log, buf[5]);
    strcat(log, "\r\n");
    UART_Log(log);
}

/*--------------------------------------------------------------------------------------------------
 * 0x301 — SENSOR1 (10ms) — accel + gyroStatus
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_Sensor1(const AirbagEcu_SensorData_t *pSensor)
{
    uint8 buf[8];
    char  log[64] = "[0x301] Ax=0x";

    buf[0] = (uint8)(((uint16)pSensor->accelX >> 8U) & 0xFFU);
    buf[1] = (uint8)((uint16)pSensor->accelX & 0xFFU);
    buf[2] = (uint8)(((uint16)pSensor->accelY >> 8U) & 0xFFU);
    buf[3] = (uint8)((uint16)pSensor->accelY & 0xFFU);
    buf[4] = (uint8)(((uint16)pSensor->accelZ >> 8U) & 0xFFU);
    buf[5] = (uint8)((uint16)pSensor->accelZ & 0xFFU);
    buf[6] = pSensor->gyroStatus;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_SENSOR1, buf, 8U);

    AppendHex8(log, buf[0]); AppendHex8(log, buf[1]);
    strcat(log, "Az=0x");
    AppendHex8(log, buf[4]); AppendHex8(log, buf[5]);
    strcat(log, "\r\n");
    UART_Log(log);
}

/*--------------------------------------------------------------------------------------------------
 * 0x302 — SENSOR2 (20ms) — pressure L/R + sideImpact + seat + belt
 *
 *   Byte | Content
 *    0-1 | pressureLeft  [hPa, uint16 BE]
 *    2-3 | pressureRight [hPa, uint16 BE]
 *    4   | sideImpactFlag (bit0=LEFT, bit1=RIGHT)
 *    5   | seatOccupancy
 *    6   | seatbeltStatus
 *    7   | XOR checksum
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor)
{
    uint8 buf[8];

    buf[0] = (uint8)((pSensor->pressureLeft  >> 8U) & 0xFFU);
    buf[1] = (uint8)(pSensor->pressureLeft   & 0xFFU);
    buf[2] = (uint8)((pSensor->pressureRight >> 8U) & 0xFFU);
    buf[3] = (uint8)(pSensor->pressureRight  & 0xFFU);
    buf[4] = pSensor->sideImpactFlag;
    buf[5] = pSensor->seatOccupancy;
    buf[6] = pSensor->seatbeltStatus;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_SENSOR2, buf, 8U);
}

/*--------------------------------------------------------------------------------------------------
 * 0x303 — SYSTEM (100ms)
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_System(const AirbagEcu_State_t *pState)
{
    uint8 buf[8];
    char  log[64] = "[0x303] state=0x";

    buf[0] = pState->systemState;
    buf[1] = pState->faultCode;
    buf[2] = pState->dtcActive;
    buf[3] = pState->ignCycleCount;
    buf[4] = (uint8)((pState->uptime >> 8U) & 0xFFU);
    buf[5] = (uint8)(pState->uptime & 0xFFU);
    buf[6] = 0x10U;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_SYSTEM, buf, 8U);

    AppendHex8(log, buf[0]);
    strcat(log, "fault=0x"); AppendHex8(log, buf[1]);
    strcat(log, "up=");
    AppendHex8(log, buf[4]); AppendHex8(log, buf[5]);
    strcat(log, "s\r\n");
    UART_Log(log);
}

/*--------------------------------------------------------------------------------------------------
 * 0x304 — MPU GYRO (10ms)
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_MpuGyro(uint16 gx, uint16 gy, uint16 gz, uint8 gyroStatus)
{
    uint8 buf[8];

    buf[0] = (uint8)((gx >> 8U) & 0xFFU);
    buf[1] = (uint8)(gx & 0xFFU);
    buf[2] = (uint8)((gy >> 8U) & 0xFFU);
    buf[3] = (uint8)(gy & 0xFFU);
    buf[4] = (uint8)((gz >> 8U) & 0xFFU);
    buf[5] = (uint8)(gz & 0xFFU);
    buf[6] = gyroStatus;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_MPU_GYRO, buf, 8U);
}
