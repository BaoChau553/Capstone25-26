/*==================================================================================================
 * airbag_can.c
 * CAN message packing and transmission for Airbag ECU.
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "airbag_can.h"
#include "Can_43_FLEXCAN.h"
#include "SchM_Can_43_FLEXCAN.h"
#include "CDD_Uart.h"
#include <string.h>

#define TX_HW_OBJECT        (Can_43_FLEXCANConf_CanHardwareObject_CanHardwareObject_1)
#define TX_TIMEOUT          (2000U)
#define UART_CHANNEL        (0U)
#define DLC_8               (8U)
#define CHECKSUM_LEN        (7U)

/* Absolute value for sint16 to uint16 conversion */
#define ABS_SINT16(x)       (((x) < (sint16)0) ? (uint16)(-(x)) : (uint16)(x))

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static uint8 Checksum_XOR(const uint8 *pData, uint8 len);
static void UART_Log(const char *str);
static void AppendHex8(char *buf, uint8 val);
static Std_ReturnType CAN_Write(Can_IdType id, const uint8 *pData, uint8 dlc);

/*******************************************************************************
 * Variables
 ******************************************************************************/

extern volatile boolean CanIf_bTxFlag;

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Compute XOR checksum across buffer.
 */
static uint8 Checksum_XOR(const uint8 *pData, uint8 len)
{
    uint8 cs = 0U;
    uint8 i = 0U;

    if (pData != NULL_PTR)
    {
        for (i = 0U; i < len; i++)
        {
            cs ^= pData[i];
        }
    }

    return cs;
}

/*
 * @brief  UART logging stub. Disabled to avoid buffer overflow during demo.
 */
static void UART_Log(const char *str)
{
    (void)str;
}

/*
 * @brief  Append 2-char hex representation of val to end of buf.
 */
static void AppendHex8(char *buf, uint8 val)
{
    const char hex[] = "0123456789ABCDEF";
    uint32 len = 0U;

    if (buf != NULL_PTR)
    {
        len = (uint32)strlen(buf);
        buf[len]     = hex[(val >> 4U) & 0x0FU];
        buf[len + 1U] = hex[val & 0x0FU];
        buf[len + 2U] = ' ';
        buf[len + 3U] = '\0';
    }
}

/*
 * @brief  Transmit CAN frame and wait for completion or timeout.
 */
static Std_ReturnType CAN_Write(Can_IdType id, const uint8 *pData, uint8 dlc)
{
    Can_PduType pdu;
    uint32 timeout = TX_TIMEOUT;
    Std_ReturnType ret = E_NOT_OK;

    if (pData != NULL_PTR)
    {
        pdu.id          = id;
        pdu.swPduHandle = 0U;
        pdu.length      = dlc;
        pdu.sdu         = (uint8 *)pData;

        CanIf_bTxFlag = FALSE;

        if (E_OK == Can_43_FLEXCAN_Write(TX_HW_OBJECT, &pdu))
        {
            while ((CanIf_bTxFlag == FALSE) && (timeout > 0U))
            {
                Can_43_FLEXCAN_MainFunction_Write();
                timeout--;
            }

            if (CanIf_bTxFlag == TRUE)
            {
                ret = E_OK;
            }
        }
    }

    return ret;
}

/*
 * @brief  Send 0x300 STATUS frame.
 */
void AirbagCAN_Send_Status(const AirbagEcu_State_t *pState)
{
    uint8 buf[DLC_8]    = {0U};
    uint8 i             = 0U;
    char  log[64]       = "[0x300] deploy=0x";

    if (pState != NULL_PTR)
    {
        buf[0] = 0U;
        for (i = 0U; i < AIRBAG_COUNT; i++)
        {
            if (pState->deployed[i] == TRUE)
            {
                buf[0] |= (uint8)(1U << i);
            }
        }
        if (buf[0] != 0U)
        {
            buf[0] |= 0x80U;
        }

        buf[1] = 0U;
        for (i = 0U; i < AIRBAG_COUNT; i++)
        {
            if (pState->deployed[i] == FALSE)
            {
                buf[1] |= (uint8)(1U << i);
            }
        }

        buf[2] = pState->triggerSource;
        buf[3] = pState->safingStatus;
        buf[4] = (uint8)((pState->crashSeverity >> 8U) & 0xFFU);
        buf[5] = (uint8)(pState->crashSeverity & 0xFFU);
        buf[6] = pState->deployCounter;
        buf[7] = Checksum_XOR(buf, CHECKSUM_LEN);

        (void)CAN_Write((Can_IdType)AIRBAG_CAN_ID_STATUS, buf, DLC_8);

        AppendHex8(log, buf[0]);
        (void)strcat(log, "sev=0x");
        AppendHex8(log, buf[4]);
        AppendHex8(log, buf[5]);
        (void)strcat(log, "\r\n");
        UART_Log(log);
    }
}

/*
 * @brief  Send 0x301 SENSOR1 frame. Pack absolute accel values.
 *
 * Layout:
 *   Byte 0-1: |accelX| mg (uint16 BE)
 *   Byte 2-3: |accelY| mg (uint16 BE)
 *   Byte 4-5: |accelZ| mg (uint16 BE)
 *   Byte 6:   gyroStatus
 *   Byte 7:   XOR checksum
 */
void AirbagCAN_Send_Sensor1(const AirbagEcu_SensorData_t *pSensor)
{
    uint8  buf[DLC_8]   = {0U};
    uint16 axAbs        = 0U;
    uint16 ayAbs        = 0U;
    uint16 azAbs        = 0U;
    char   log[64]      = "[0x301] Ax=0x";

    if (pSensor != NULL_PTR)
    {
        axAbs = ABS_SINT16(pSensor->accelX);
        ayAbs = ABS_SINT16(pSensor->accelY);
        azAbs = ABS_SINT16(pSensor->accelZ);

        buf[0] = (uint8)((axAbs >> 8U) & 0xFFU);
        buf[1] = (uint8)(axAbs & 0xFFU);
        buf[2] = (uint8)((ayAbs >> 8U) & 0xFFU);
        buf[3] = (uint8)(ayAbs & 0xFFU);
        buf[4] = (uint8)((azAbs >> 8U) & 0xFFU);
        buf[5] = (uint8)(azAbs & 0xFFU);
        buf[6] = pSensor->gyroStatus;
        buf[7] = Checksum_XOR(buf, CHECKSUM_LEN);

        (void)CAN_Write((Can_IdType)AIRBAG_CAN_ID_SENSOR1, buf, DLC_8);

        AppendHex8(log, buf[0]);
        AppendHex8(log, buf[1]);
        (void)strcat(log, "Az=0x");
        AppendHex8(log, buf[4]);
        AppendHex8(log, buf[5]);
        (void)strcat(log, "\r\n");
        UART_Log(log);
    }
}

/*
 * @brief  Send 0x302 SENSOR2 frame — pressure L/R + sideImpact + seat + belt.
 *
 * Layout:
 *   Byte 0-1: pressureLeft   (hPa, uint16 BE)
 *   Byte 2-3: pressureRight  (hPa, uint16 BE)
 *   Byte 4:   sideImpactFlag (bit0=LEFT, bit1=RIGHT)
 *   Byte 5:   seatOccupancy
 *   Byte 6:   seatbeltStatus
 *   Byte 7:   XOR checksum
 */
void AirbagCAN_Send_Sensor2(const AirbagEcu_SensorData_t *pSensor)
{
    uint8 buf[DLC_8] = {0U};

    if (pSensor != NULL_PTR)
    {
        buf[0] = (uint8)((pSensor->pressureLeft  >> 8U) & 0xFFU);
        buf[1] = (uint8)(pSensor->pressureLeft   & 0xFFU);
        buf[2] = (uint8)((pSensor->pressureRight >> 8U) & 0xFFU);
        buf[3] = (uint8)(pSensor->pressureRight  & 0xFFU);
        buf[4] = pSensor->sideImpactFlag;
        buf[5] = pSensor->seatOccupancy;
        buf[6] = pSensor->seatbeltStatus;
        buf[7] = Checksum_XOR(buf, CHECKSUM_LEN);

        (void)CAN_Write((Can_IdType)AIRBAG_CAN_ID_SENSOR2, buf, DLC_8);
    }
}

/*
 * @brief  Send 0x303 SYSTEM frame.
 */
void AirbagCAN_Send_System(const AirbagEcu_State_t *pState)
{
    uint8 buf[DLC_8] = {0U};
    char  log[64]    = "[0x303] state=0x";

    if (pState != NULL_PTR)
    {
        buf[0] = pState->systemState;
        buf[1] = pState->faultCode;
        buf[2] = pState->dtcActive;
        buf[3] = pState->ignCycleCount;
        buf[4] = (uint8)((pState->uptime >> 8U) & 0xFFU);
        buf[5] = (uint8)(pState->uptime & 0xFFU);
        buf[6] = 0x10U;
        buf[7] = Checksum_XOR(buf, CHECKSUM_LEN);

        (void)CAN_Write((Can_IdType)AIRBAG_CAN_ID_SYSTEM, buf, DLC_8);

        AppendHex8(log, buf[0]);
        (void)strcat(log, "fault=0x");
        AppendHex8(log, buf[1]);
        (void)strcat(log, "up=");
        AppendHex8(log, buf[4]);
        AppendHex8(log, buf[5]);
        (void)strcat(log, "s\r\n");
        UART_Log(log);
    }
}

/*
 * @brief  Send 0x304 MPU GYRO frame (signed gyro values).
 *
 * Layout:
 *   Byte 0-1: gyroX (sint16 BE, two's complement)
 *   Byte 2-3: gyroY (sint16 BE)
 *   Byte 4-5: gyroZ (sint16 BE)
 *   Byte 6:   gyroStatus
 *   Byte 7:   XOR checksum
 */
void AirbagCAN_Send_MpuGyro(sint16 gx, sint16 gy, sint16 gz, uint8 gyroStatus)
{
    uint8 buf[DLC_8] = {0U};

    /* Cast to uint16 to shift/mask; bit pattern preserved (two's complement) */
    buf[0] = (uint8)(((uint16)gx >> 8U) & 0xFFU);
    buf[1] = (uint8)((uint16)gx & 0xFFU);
    buf[2] = (uint8)(((uint16)gy >> 8U) & 0xFFU);
    buf[3] = (uint8)((uint16)gy & 0xFFU);
    buf[4] = (uint8)(((uint16)gz >> 8U) & 0xFFU);
    buf[5] = (uint8)((uint16)gz & 0xFFU);
    buf[6] = gyroStatus;
    buf[7] = Checksum_XOR(buf, CHECKSUM_LEN);

    (void)CAN_Write((Can_IdType)AIRBAG_CAN_ID_MPU_GYRO, buf, DLC_8);
}
