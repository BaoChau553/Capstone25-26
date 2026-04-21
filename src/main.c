/*==================================================================================================
 * main.c — Airbag ECU CAN TX to HeadUnit
 * Test: Cangaroo gửi ID=0x400, data[0] để kích hoạt crash giả lập
 *   0x01 = Frontal crash   0x02 = Side crash
 *   0x03 = Rollover        0xFF = Reset tất cả
 *==================================================================================================*/
#include "Mcu.h"
#include "Platform.h"
#include "Port.h"
#include "Can_43_FLEXCAN.h"
#include "SchM_Can_43_FLEXCAN.h"
#include "CDD_Uart.h"
#include "Lpuart_Uart_Ip_Irq.h"
#include "airbag_can.h"
#include <string.h>

/* ~10ms software delay at 80MHz — calib bằng oscilloscope */
#define DELAY_10MS      800000U

volatile boolean        CanIf_bTxFlag           = FALSE;
uint8                   CanIf_u8TxConfirmCnt     = 0U;
uint8                   CanIf_u8RxIndicationCnt  = 0U;

/* ECU state và sensor data */
static AirbagEcu_State_t      g_EcuState;
static AirbagEcu_SensorData_t g_SensorData;
static volatile boolean       g_SendStatusNow = FALSE;

/*--------------------------------------------------------------------------------------------------
 * Stub sensor reads — thay bằng CDD calls sau này
 *--------------------------------------------------------------------------------------------------*/
static void ReadAllSensors(void)
{
    /* TODO: thay bằng CDD_ADXL345_GetData(&g_SensorData.accelX, ...) */
    g_SensorData.accelX       = 0;
    g_SensorData.accelY       = 0;
    g_SensorData.accelZ       = 1000;  /* 1g bình thường */
    g_SensorData.gyroStatus   = 0x00U;

    /* TODO: thay bằng CDD_BMP280_GetPressure() */
    g_SensorData.pressureSide = 1013U;

    /* TODO: thay bằng Dio_ReadChannel(SEAT_DRIVER) */
    g_SensorData.seatOccupancy  = 0x03U;  /* Cả 2 ghế có người */
    g_SensorData.seatbeltStatus = 0x03U;  /* Cả 2 đều thắt dây */
}

/*--------------------------------------------------------------------------------------------------
 * Callbacks
 *--------------------------------------------------------------------------------------------------*/
void CanIf_ControllerBusOff(uint8 ControllerId)       { (void)ControllerId; }
void CanIf_ControllerModeIndication(uint8 c, Can_ControllerStateType m) { (void)c; (void)m; }

void CanIf_TxConfirmation(PduIdType CanTxPduId)
{
    CanIf_u8TxConfirmCnt++;
    CanIf_bTxFlag = TRUE;
    (void)CanTxPduId;
}

/*
 * Test command interface từ Cangaroo:
 * ID=0x400, DLC=8
 *   data[0]=0x01 → Frontal crash (airbag 0,1)
 *   data[0]=0x02 → Side crash (airbag 2,3,4,5)
 *   data[0]=0x03 → Rollover (tất cả 6 airbag)
 *   data[0]=0xFF → Reset ECU state
 */
void CanIf_RxIndication(const Can_HwType *Mailbox, const PduInfoType *PduInfoPtr)
{
    CanIf_u8RxIndicationCnt++;

    if ((Mailbox == NULL_PTR) || (PduInfoPtr == NULL_PTR)) return;
    if (PduInfoPtr->SduDataPtr == NULL_PTR) return;
    if (Mailbox->CanId != 0x400U) return;

    switch (PduInfoPtr->SduDataPtr[0])
    {
        case 0x01U: /* Frontal */
            g_EcuState.deployed[AIRBAG_IDX_FRONTAL_L] = TRUE;
            g_EcuState.deployed[AIRBAG_IDX_FRONTAL_R] = TRUE;
            g_EcuState.triggerSource = AIRBAG_TRIGGER_FRONTAL;
            g_EcuState.crashSeverity = 850U;
            g_EcuState.deployCounter++;
            g_EcuState.systemState   = AIRBAG_STATE_POSTCRASH;
            g_SendStatusNow = TRUE;
            break;

        case 0x02U: /* Side */
            g_EcuState.deployed[AIRBAG_IDX_SIDE_L]    = TRUE;
            g_EcuState.deployed[AIRBAG_IDX_SIDE_R]    = TRUE;
            g_EcuState.deployed[AIRBAG_IDX_CURTAIN_L] = TRUE;
            g_EcuState.deployed[AIRBAG_IDX_CURTAIN_R] = TRUE;
            g_EcuState.triggerSource = AIRBAG_TRIGGER_SIDE;
            g_EcuState.crashSeverity = 620U;
            g_EcuState.deployCounter++;
            g_EcuState.systemState   = AIRBAG_STATE_POSTCRASH;
            g_SendStatusNow = TRUE;
            break;

        case 0x03U: /* Rollover — tất cả 6 */
        {
            uint8 i;
            for (i = 0U; i < AIRBAG_COUNT; i++) { g_EcuState.deployed[i] = TRUE; }
            g_EcuState.triggerSource = AIRBAG_TRIGGER_ROLLOVER;
            g_EcuState.crashSeverity = 1000U;
            g_EcuState.deployCounter++;
            g_EcuState.systemState   = AIRBAG_STATE_POSTCRASH;
            g_SendStatusNow = TRUE;
            break;
        }

        case 0xFFU: /* Reset */
        {
            uint8 i;
            for (i = 0U; i < AIRBAG_COUNT; i++) { g_EcuState.deployed[i] = FALSE; }
            g_EcuState.triggerSource = AIRBAG_TRIGGER_NONE;
            g_EcuState.crashSeverity = 0U;
            g_EcuState.systemState   = AIRBAG_STATE_NORMAL;
            g_SendStatusNow = TRUE;
            break;
        }

        default: break;
    }
}

/*--------------------------------------------------------------------------------------------------
 * Main
 *--------------------------------------------------------------------------------------------------*/
int main(void)
{
    uint32 tick      = 0U;   /* Mỗi tick ≈ 10ms */
    uint32 delayCnt;

    /* Init ECU state */
    uint8 i;
    for (i = 0U; i < AIRBAG_COUNT; i++) { g_EcuState.deployed[i] = FALSE; }
    g_EcuState.triggerSource  = AIRBAG_TRIGGER_NONE;
    g_EcuState.crashSeverity  = 0U;
    g_EcuState.safingStatus   = 0x00U;
    g_EcuState.deployCounter  = 0U;
    g_EcuState.systemState    = AIRBAG_STATE_NORMAL;
    g_EcuState.faultCode      = AIRBAG_FAULT_NONE;
    g_EcuState.dtcActive      = 0x00U;
    g_EcuState.ignCycleCount  = 1U;
    g_EcuState.uptime         = 0U;

    /* Platform & MCU init */
    Platform_Init(NULL_PTR);
#if (MCU_PRECOMPILE_SUPPORT == STD_ON)
    Mcu_Init(NULL_PTR);
#else
    Mcu_Init(&Mcu_Config);
#endif
    Mcu_InitClock(McuClockSettingConfig_0);
#if (MCU_NO_PLL == STD_OFF)
    while (MCU_PLL_LOCKED != Mcu_GetPllStatus()) {}
    Mcu_DistributePllClock();
#endif
    Mcu_SetMode(McuModeSettingConf_0);

    Port_Init(NULL_PTR);
    Uart_Init(NULL_PTR);

#if (CAN_43_FLEXCAN_PRECOMPILE_SUPPORT == STD_ON)
    Can_43_FLEXCAN_Init(NULL_PTR);
#else
    Can_43_FLEXCAN_Init(&Can_43_FLEXCAN_Config);
#endif
    Can_43_FLEXCAN_SetControllerMode(
        Can_43_FLEXCANConf_CanController_CanController_0,
        CAN_CS_STARTED);

    /* Banner */
    Uart_AsyncSend(0U, (const uint8 *)"=== Airbag ECU Ready ===\r\n"
                                       "Send ID=0x400 data[0]=01/02/03/FF to test\r\n", 72U);
    volatile uint32 d = 10000U; while (d-- > 0U) {}

    /* Send initial status */
    AirbagCAN_Send_Status(&g_EcuState);

    /*==============================================================================================
     * MAIN LOOP — tick-based scheduling
     *   Every  1 tick (10ms)  : send 0x301 sensor1
     *   Every  2 ticks (20ms) : send 0x302 sensor2
     *   Every 10 ticks (100ms): send 0x303 system
     *   Every 100 ticks (1s)  : increment uptime
     *   Any tick              : send 0x300 if event pending
     *==============================================================================================*/
    while (1)
    {
        /* ---- Read sensors ---- */
        ReadAllSensors();

        /* ---- Event: crash deploy → gửi 0x300 ngay ---- */
        if (g_SendStatusNow == TRUE)
        {
            g_SendStatusNow = FALSE;
            AirbagCAN_Send_Status(&g_EcuState);
        }

        /* ---- Periodic 0x301 mỗi 10ms ---- */
        AirbagCAN_Send_Sensor1(&g_SensorData);

        /* ---- Periodic 0x302 mỗi 20ms ---- */
        if ((tick % 2U) == 0U)
        {
            AirbagCAN_Send_Sensor2(&g_SensorData);
        }

        /* ---- Periodic 0x303 mỗi 100ms ---- */
        if ((tick % 10U) == 0U)
        {
            AirbagCAN_Send_System(&g_EcuState);
        }

        /* ---- Uptime mỗi 1 giây ---- */
        if ((tick % 100U) == 0U)
        {
            g_EcuState.uptime++;
        }

        tick++;

        /* ---- Software delay ~10ms ---- */
        delayCnt = DELAY_10MS;
        while (delayCnt > 0U)
        {
            Can_43_FLEXCAN_MainFunction_Read();   /* Poll RX */
            delayCnt--;
        }
    }

    return 0U;
}
