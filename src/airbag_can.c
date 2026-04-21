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
    volatile uint32 d;
    uint32 len = (uint32)strlen(str);
    if (len == 0U) return;
    Uart_AsyncSend(UART_CHANNEL, (const uint8 *)str, len);
    d = 5000U; while (d-- > 0U) {}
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
 * 0x300 — AIRBAG_STATUS (event-driven, gọi ngay khi có crash)
 *
 * Byte | Content
 *  0   | deployFlags  [bit0-5=airbag deployed, bit7=any]
 *  1   | readyFlags   [bit0-5=airbag ready]
 *  2   | triggerSource
 *  3   | safingStatus [bit0=safing1, bit1=safing2]
 *  4   | crashSeverity high byte
 *  5   | crashSeverity low byte
 *  6   | deployCounter
 *  7   | XOR checksum
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState)
{
    uint8 buf[8];
    uint8 i;
    char  log[64] = "[0x300] deploy=0x";

    buf[0] = 0U;
    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (pState->deployed[i] == TRUE)
        {
            buf[0] |= (uint8)(1U << i);
        }
    }
    if (buf[0] != 0U) { buf[0] |= 0x80U; }  /* bit7 = any deployed */

    /* Ready only when no deployment has happened */
    buf[1] = (buf[0] == 0U) ? 0x3FU : 0x00U;
    buf[2] = pState->triggerSource;
    buf[3] = pState->safingStatus;
    buf[4] = (uint8)((pState->crashSeverity >> 8U) & 0xFFU);
    buf[5] = (uint8)(pState->crashSeverity & 0xFFU);
    buf[6] = pState->deployCounter;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_STATUS, buf, 8U);

    /* UART log: [0x300] deploy=0xXX severity=0xXXXX cs=0xXX */
    AppendHex8(log, buf[0]);
    strcat(log, "sev=0x");
    AppendHex8(log, buf[4]);
    AppendHex8(log, buf[5]);
    strcat(log, "\r\n");
    UART_Log(log);
}

/*--------------------------------------------------------------------------------------------------
 * 0x301 — AIRBAG_SENSOR_1 (10ms)
 *
 * Byte | Content
 *  0-1 | accelX [mg, int16 big-endian]
 *  2-3 | accelY [mg]
 *  4-5 | accelZ [mg]
 *  6   | gyroStatus [bit0=impact, bit1=rollover]
 *  7   | XOR checksum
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
 * 0x302 — AIRBAG_SENSOR_2 (20ms)
 *
 * Byte | Content
 *  0-1 | pressureSide [hPa, uint16 big-endian]
 *  2   | seatOccupancy [bit0=driver, bit1=passenger]
 *  3   | seatbeltStatus [bit0=driver, bit1=passenger]
 *  4   | suppressFlag  [bit0=passenger airbag suppressed]
 *  5-6 | reserved
 *  7   | XOR checksum
 *--------------------------------------------------------------------------------------------------*/
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor)
{
    uint8 buf[8];
    char  log[64] = "[0x302] seat=0x";

    buf[0] = (uint8)((pSensor->pressureSide >> 8U) & 0xFFU);
    buf[1] = (uint8)(pSensor->pressureSide & 0xFFU);
    buf[2] = pSensor->seatOccupancy;
    buf[3] = pSensor->seatbeltStatus;
    /* Suppress passenger airbag nếu ghế trống */
    buf[4] = ((pSensor->seatOccupancy & 0x02U) == 0U) ? 0x01U : 0x00U;
    buf[5] = 0x00U;
    buf[6] = 0x00U;
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_SENSOR2, buf, 8U);

    AppendHex8(log, buf[2]);
    strcat(log, "belt=0x"); AppendHex8(log, buf[3]);
    strcat(log, "sup=0x");  AppendHex8(log, buf[4]);
    strcat(log, "\r\n");
    UART_Log(log);
}

/*--------------------------------------------------------------------------------------------------
 * 0x303 — AIRBAG_SYSTEM (100ms)
 *
 * Byte | Content
 *  0   | systemState
 *  1   | faultCode
 *  2   | dtcActive bitmask
 *  3   | ignCycleCount
 *  4-5 | uptime [s, uint16 big-endian]
 *  6   | SW version BCD (0x10 = v1.0)
 *  7   | XOR checksum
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
    buf[6] = 0x10U;  /* v1.0 */
    buf[7] = Checksum_XOR(buf, 7U);

    CAN_Write((Can_IdType)AIRBAG_CAN_ID_SYSTEM, buf, 8U);

    AppendHex8(log, buf[0]);
    strcat(log, "fault=0x"); AppendHex8(log, buf[1]);
    strcat(log, "up=");
    AppendHex8(log, buf[4]); AppendHex8(log, buf[5]);
    strcat(log, "s\r\n");
    UART_Log(log);
}
