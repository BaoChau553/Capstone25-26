/*==================================================================================================
 * main.c — Airbag ECU
 *
 * Sensors:
 *   - ADXL345    LPSPI0 PCS1 (PTB5)    accel
 *   - MPU9250    LPSPI0 PCS3 (PTA15)   gyro
 *   - BMP280_L   LPSPI0 PCS0 (PTB0)    pressure LEFT
 *   - BMP280_R   LPSPI0 PCS2 (PTE6)    pressure RIGHT
 *   - FSR402 D   ADC1   SE8  (PTB13)   seat Driver
 *   - FSR402 P   ADC1   SE7  (PTB12)   seat Passenger
 *   - SAFING SW  Dio    PTD17          mechanical inertia switch (SS12D10)
 *
 * Deploy logic:
 *   ADXL_crash AND Safing_armed -> Deploy
 *
 * THAY DOI SO VOI PHIEN BAN TRUOC:
 *   [1] CanIf_RxIndication: bo filter cung "!= 0x400", them xu ly 0x401
 *       -> 0x400 goi ProcessTestCmd(), 0x401 goi ProcessInjectCmd()
 *   [2] Vong lap chinh: xoa dinh nghia ham long (AirbagLogic_UpdateSafing)
 *       trong main(), thay bang loi goi ham binh thuong.
 *==================================================================================================*/
#include "Mcu.h"
#include "Platform.h"
#include "Port.h"
#include "Dio.h"
#include "Can_43_FLEXCAN.h"
#include "SchM_Can_43_FLEXCAN.h"
#include "CDD_Uart.h"
#include "Lpuart_Uart_Ip_Irq.h"
#include "Spi.h"
#include "Adc.h"
#include "AirbagLogic.h"
#include "airbag_can.h"
#include "AirbagDeploy.h"
#include "CDD_ADXL345.h"
#include "CDD_MPU9250.h"
#include "CDD_BMP280.h"
#include "CDD_FSR402.h"
#include "CDD_Safing.h"
#include <string.h>

#define DELAY_10MS      800000U

volatile boolean CanIf_bTxFlag           = FALSE;
uint8            CanIf_u8TxConfirmCnt    = 0U;
uint8            CanIf_u8RxIndicationCnt = 0U;

void CanIf_ControllerBusOff(uint8 ControllerId)     { (void)ControllerId; }
void CanIf_ControllerModeIndication(uint8 c, Can_ControllerStateType m) { (void)c; (void)m; }

void CanIf_TxConfirmation(PduIdType CanTxPduId)
{
    CanIf_u8TxConfirmCnt++;
    CanIf_bTxFlag = TRUE;
    (void)CanTxPduId;
}

/*==================================================================================================
 * [CHANGE 1] CanIf_RxIndication
 *
 * Truoc: if (Mailbox->CanId != 0x400U) return;  <- chan cung moi ID khac
 *        AirbagLogic_ProcessTestCmd(data[0]);
 *
 * Sau:   0x400 -> ProcessTestCmd()   (deploy truc tiep, khong qua safing gate)
 *        0x401 -> ProcessInjectCmd() (gia lap sensor, di qua safing gate)
 *        ID khac -> bo qua (implicit)
 *==================================================================================================*/
void CanIf_RxIndication(const Can_HwType *Mailbox, const PduInfoType *PduInfoPtr)
{
    CanIf_u8RxIndicationCnt++;
    if ((Mailbox == NULL_PTR) || (PduInfoPtr == NULL_PTR)) return;
    if (PduInfoPtr->SduDataPtr == NULL_PTR)                return;

    if (Mailbox->CanId == 0x400U)
    {
        /* Test cmd: deploy truc tiep khong qua safing logic */
        AirbagLogic_ProcessTestCmd(PduInfoPtr->SduDataPtr[0]);
    }
    else if (Mailbox->CanId == 0x401U)
    {
        /* Inject cmd: gia lap accel/safing de test toan bo luong logic */
        AirbagLogic_ProcessInjectCmd(PduInfoPtr->SduDataPtr);
    }
}

int main(void)
{
    uint32         tick = 0U;
    uint32         delayCnt;
    ADXL345_Data_t adxlData;
    MPU9250_Data_t mpuData;
    BMP280_Data_t  bmpL, bmpR;
    uint8          gyroStatus = 0U;
    sint16         gx_dps = 0, gy_dps = 0, gz_dps = 0;
    uint16         ax_mg = 0,  ay_mg = 0,  az_mg = 0;
    uint16         p_left_hpa = 1013U, p_right_hpa = 1013U;
    uint8          side_flag  = 0U;
    uint16         fsrDriver = 0U, fsrPassenger = 0U;
    boolean        safingArmed = FALSE;

    (void)memset(&adxlData, 0, sizeof(adxlData));
    (void)memset(&mpuData,  0, sizeof(mpuData));
    (void)memset(&bmpL,     0, sizeof(bmpL));
    (void)memset(&bmpR,     0, sizeof(bmpR));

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

    Spi_Init(NULL_PTR);
    Adc_Init(NULL_PTR);

    AirbagLogic_Init();
    AirbagDeploy_Init();

    /* ---- Sensors ---- */
    if (CDD_ADXL345_Init() != ADXL345_OK)
        Uart_AsyncSend(0U, (const uint8 *)"ADXL345 FAIL\r\n", 14U);
    else
        Uart_AsyncSend(0U, (const uint8 *)"ADXL345 OK\r\n", 12U);
    { volatile uint32 d = 50000U; while (d-- > 0U) {} }

    if (CDD_MPU9250_Init() == MPU9250_OK)
        Uart_AsyncSend(0U, (const uint8 *)"MPU9250 OK\r\n", 12U);
    else
        Uart_AsyncSend(0U, (const uint8 *)"MPU9250 FAIL\r\n", 14U);
    { volatile uint32 d = 50000U; while (d-- > 0U) {} }

    if (CDD_BMP280_Init(BMP280_SIDE_LEFT) == BMP280_OK)
        Uart_AsyncSend(0U, (const uint8 *)"BMP_L OK\r\n", 10U);
    else
        Uart_AsyncSend(0U, (const uint8 *)"BMP_L FAIL\r\n", 12U);
    { volatile uint32 d = 50000U; while (d-- > 0U) {} }

    if (CDD_BMP280_Init(BMP280_SIDE_RIGHT) == BMP280_OK)
        Uart_AsyncSend(0U, (const uint8 *)"BMP_R OK\r\n", 10U);
    else
        Uart_AsyncSend(0U, (const uint8 *)"BMP_R FAIL\r\n", 12U);
    { volatile uint32 d = 50000U; while (d-- > 0U) {} }

    CDD_FSR402_Init();
    Uart_AsyncSend(0U, (const uint8 *)"FSR402 OK\r\n", 11U);
    { volatile uint32 d = 50000U; while (d-- > 0U) {} }

    CDD_Safing_Init();
    Uart_AsyncSend(0U, (const uint8 *)"SAFING OK\r\n", 11U);
    { volatile uint32 d = 10000U; while (d-- > 0U) {} }

    Uart_AsyncSend(0U, (const uint8 *)"=== Airbag ECU Ready ===\r\n", 26U);
    { volatile uint32 d = 10000U; while (d-- > 0U) {} }

    AirbagCAN_Send_Status(AirbagLogic_GetState());

    while (1)
    {
        /* 1. MPU9250 — gyro */
        if (CDD_MPU9250_Read(&mpuData) == MPU9250_OK)
        {
            gyroStatus = mpuData.gyroStatus;
            gx_dps     = mpuData.gx_dps;
            gy_dps     = mpuData.gy_dps;
            gz_dps     = mpuData.gz_dps;
        }

        /* 2. ADXL345 — accel */
        if (CDD_ADXL345_Read(&adxlData) == ADXL345_OK)
        {
            ax_mg = (uint16)adxlData.ax_mg;
            ay_mg = (uint16)adxlData.ay_mg;
            az_mg = (uint16)adxlData.az_mg;
            AirbagLogic_UpdateAccel(ax_mg, ay_mg, az_mg, gyroStatus);
        }

        /* 3. Safing switch — moi tick
         * [CHANGE 2] Truoc: dinh nghia ham AirbagLogic_UpdateSafing long trong main() <- loi bien dich
         *            Sau:   loi goi ham binh thuong.
         *            Guard s_SafingOverride nam trong AirbagLogic.c, khong can xu ly o day. */
        safingArmed = CDD_Safing_IsArmed();
        AirbagLogic_UpdateSafing(safingArmed);

        /* 4. BMP280 LEFT + RIGHT moi 50ms */
        if ((tick % 5U) == 0U)
        {
            if (CDD_BMP280_Read(BMP280_SIDE_LEFT, &bmpL) == BMP280_OK)
                p_left_hpa = (uint16)(bmpL.pressure_pa / 100U);
            if (CDD_BMP280_Read(BMP280_SIDE_RIGHT, &bmpR) == BMP280_OK)
                p_right_hpa = (uint16)(bmpR.pressure_pa / 100U);

            side_flag = 0U;
            if (bmpL.sideImpact) { side_flag |= 0x01U; }
            if (bmpR.sideImpact) { side_flag |= 0x02U; }

            AirbagLogic_UpdatePressure(p_left_hpa, p_right_hpa, side_flag);
        }

        /* 5. FSR402 moi 100ms */
        if ((tick % 10U) == 0U)
        {
            (void)CDD_FSR402_GetRaw(CDD_FSR402_SENSOR_DRIVER,    &fsrDriver);
            (void)CDD_FSR402_GetRaw(CDD_FSR402_SENSOR_PASSENGER, &fsrPassenger);
            AirbagLogic_UpdateSeat(fsrDriver, fsrPassenger);
        }

        /* 6. State machine — bao gom safing-gated crash detection */
        AirbagLogic_Run();

        /* 7. Event-driven CAN */
        if (AirbagLogic_IsStatusPending() == TRUE)
        {
            AirbagLogic_ClearStatusPending();
            AirbagCAN_Send_Status(AirbagLogic_GetState());
        }

        AirbagDeploy_Run();

        /* 8. Periodic CAN TX */
        AirbagCAN_Send_Sensor1(AirbagLogic_GetSensorData());             /* 0x301 */
        AirbagCAN_Send_MpuGyro(gx_dps, gy_dps, gz_dps, gyroStatus);      /* 0x304 */

        if ((tick % 2U)   == 0U) { AirbagCAN_Send_Sensor2(AirbagLogic_GetSensorData()); }
        if ((tick % 10U)  == 0U) { AirbagCAN_Send_System(AirbagLogic_GetState()); }
        if ((tick % 100U) == 0U) { AirbagLogic_IncrementUptime(); }

        tick++;

        delayCnt = DELAY_10MS;
        while (delayCnt > 0U)
        {
            Can_43_FLEXCAN_MainFunction_Read();
            delayCnt--;
        }
    }

    return 0U;
}
