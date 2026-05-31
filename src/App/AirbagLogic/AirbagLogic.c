/*==================================================================================================
 * AirbagLogic.c
 *
 * Crash detection algorithm voi SAFING SWITCH:
 *
 *   ADXL accel (electronic) ─┐
 *                            ├── AND ──► Deploy
 *   Safing switch (mechanic)─┘
 *
 * Mo phong inertia switch trong ECU airbag co dien:
 *   - ADXL detect = primary source (accel sensor)
 *   - Safing switch = independent confirmation (mechanical)
 *   - AND logic chong false trigger tu single-point sensor failure
 *
 * THAY DOI SO VOI PHIEN BAN TRUOC:
 *   [1] Them bien s_SafingOverride — cho phep inject arm/disarm qua CAN 0x401
 *       ma khong bi main loop overwrite moi tick.
 *   [2] AirbagLogic_UpdateSafing() them guard: neu s_SafingOverride == TRUE
 *       thi bo qua gia tri tu sensor vat ly (PTD17).
 *   [3] Them ham AirbagLogic_ProcessInjectCmd() xu ly lenh tu CAN 0x401:
 *       0x20 arm safing, 0x21 disarm, 0x30 inject frontal, 0x31 side L,
 *       0x32 side R, 0x10 custom accel (byte 1-4), 0x00 clear.
 *==================================================================================================*/
#include "AirbagLogic.h"

/*==================================================================================================
 * Private variables
 *==================================================================================================*/
static AirbagEcu_State_t      s_State;
static AirbagEcu_SensorData_t s_SensorData;
static volatile boolean        s_StatusPending = FALSE;
static volatile boolean        s_SafingArmed   = FALSE;

/* [CHANGE 1] Bien override: TRUE khi inject arm/disarm dang active,
 * ngan main loop ghi de s_SafingArmed moi tick.                        */
static boolean s_SafingOverride = FALSE;

/*==================================================================================================
 * Private functions
 *==================================================================================================*/
static void ResetDeployFlags(void)
{
    uint8 i;
    for (i = 0U; i < AIRBAG_COUNT; i++) { s_State.deployed[i] = FALSE; }
    s_State.triggerSource = AIRBAG_TRIGGER_NONE;
    s_State.crashSeverity = 0U;
    s_State.systemState   = AIRBAG_STATE_NORMAL;
    s_State.safingStatus  = 0x00U;
}

static boolean ShouldDeployPassenger(void)
{
    boolean seatOccupied = ((s_SensorData.seatOccupancy  & 0x02U) != 0U);
    boolean beltOn       = ((s_SensorData.seatbeltStatus & 0x02U) != 0U);
    return (boolean)(seatOccupied && beltOn);
}

static void TriggerFrontal(boolean bothSides, uint16 severity)
{
    s_State.deployed[AIRBAG_IDX_FRONTAL_L] = TRUE;
    s_State.deployed[AIRBAG_IDX_FRONTAL_R] = (bothSides == TRUE)
                                              ? ShouldDeployPassenger()
                                              : FALSE;
    s_State.triggerSource = AIRBAG_TRIGGER_FRONTAL;
    s_State.crashSeverity = severity;
    s_State.deployCounter++;
    s_State.systemState   = AIRBAG_STATE_POSTCRASH;
    s_StatusPending       = TRUE;
}

static void TriggerSide(boolean isLeft, uint16 severity)
{
    if (isLeft == TRUE)
    {
        s_State.deployed[AIRBAG_IDX_SIDE_L]    = TRUE;
        s_State.deployed[AIRBAG_IDX_CURTAIN_L] = TRUE;
    }
    else
    {
        s_State.deployed[AIRBAG_IDX_SIDE_R]    = TRUE;
        s_State.deployed[AIRBAG_IDX_CURTAIN_R] = TRUE;
    }
    s_State.triggerSource = AIRBAG_TRIGGER_SIDE;
    s_State.crashSeverity = severity;
    s_State.deployCounter++;
    s_State.systemState   = AIRBAG_STATE_POSTCRASH;
    s_StatusPending       = TRUE;
}

static void TriggerRollover(void)
{
    uint8 i;
    for (i = 0U; i < AIRBAG_COUNT; i++) { s_State.deployed[i] = TRUE; }
    s_State.triggerSource = AIRBAG_TRIGGER_ROLLOVER;
    s_State.crashSeverity = 1000U;
    s_State.deployCounter++;
    s_State.systemState   = AIRBAG_STATE_POSTCRASH;
    s_StatusPending       = TRUE;
}

/*==================================================================================================
 * CrashDetect — phat hien va cham tu ADXL accel data
 *==================================================================================================*/
static uint8 CrashDetect(void)
{
    uint16 ax = s_SensorData.accelX;
    uint16 ay = s_SensorData.accelY;

    if (ax > THRESHOLD_FRONTAL_MG) { return 1U; }
    if (ay > THRESHOLD_SIDE_MG)
    {
        if      ((s_SensorData.sideImpactFlag & 0x01U) != 0U) return 2U;
        else if ((s_SensorData.sideImpactFlag & 0x02U) != 0U) return 3U;
        else                                                   return 2U;
    }
    return 0U;
}

/*==================================================================================================
 * Public API
 *==================================================================================================*/
void AirbagLogic_Init(void)
{
    uint8 i;
    for (i = 0U; i < AIRBAG_COUNT; i++) { s_State.deployed[i] = FALSE; }
    s_State.triggerSource  = AIRBAG_TRIGGER_NONE;
    s_State.crashSeverity  = 0U;
    s_State.safingStatus   = 0x00U;
    s_State.deployCounter  = 0U;
    s_State.systemState    = AIRBAG_STATE_NORMAL;
    s_State.faultCode      = AIRBAG_FAULT_NONE;
    s_State.dtcActive      = 0x00U;
    s_State.ignCycleCount  = 1U;
    s_State.uptime         = 0U;

    s_SensorData.accelX         = 0U;
    s_SensorData.accelY         = 0U;
    s_SensorData.accelZ         = 0U;
    s_SensorData.gyroStatus     = 0x00U;
    s_SensorData.pressureLeft   = 1013U;
    s_SensorData.pressureRight  = 1013U;
    s_SensorData.sideImpactFlag = 0x00U;
    s_SensorData.pressureSide   = 1013U;
    s_SensorData.seatOccupancy  = 0x00U;
    s_SensorData.seatbeltStatus = 0x03U;

    s_StatusPending  = FALSE;
    s_SafingArmed    = FALSE;
    s_SafingOverride = FALSE;
}

/*==================================================================================================
 * Run() — chay moi tick 10ms
 *==================================================================================================*/
void AirbagLogic_Run(void)
{
    uint8 crashType;

    if (s_State.systemState == AIRBAG_STATE_POSTCRASH) { return; }

    crashType = CrashDetect();
    if (crashType == 0U) { return; }

    if (s_SafingArmed == FALSE)
    {
        s_State.systemState = AIRBAG_STATE_WARNING;
        s_State.faultCode   = AIRBAG_FAULT_NONE;
        s_StatusPending     = TRUE;
        return;
    }

    s_State.safingStatus = 0x01U;

    switch (crashType)
    {
        case 1U: TriggerFrontal(ShouldDeployPassenger(), s_SensorData.accelX); break;
        case 2U: TriggerSide(TRUE,  s_SensorData.accelY); break;
        case 3U: TriggerSide(FALSE, s_SensorData.accelY); break;
        default: break;
    }
}

/*==================================================================================================
 * ProcessTestCmd — lenh test truc tiep tu CAN 0x400 (khong can safing)
 *==================================================================================================*/
void AirbagLogic_ProcessTestCmd(uint8 cmd)
{
    switch (cmd)
    {
        case TEST_CMD_FRONTAL_DRIVER: TriggerFrontal(FALSE, 850U); break;
        case TEST_CMD_FRONTAL_BOTH:   TriggerFrontal(TRUE,  850U); break;
        case TEST_CMD_SIDE_LEFT:      TriggerSide(TRUE,  620U);    break;
        case TEST_CMD_SIDE_RIGHT:     TriggerSide(FALSE, 620U);    break;
        case TEST_CMD_ROLLOVER:       TriggerRollover();            break;
        case TEST_CMD_RESET:
            ResetDeployFlags();
            s_SafingOverride = FALSE;
            s_SafingArmed    = FALSE;
            s_StatusPending  = TRUE;
            s_SensorData.accelX         = 0U;
            s_SensorData.accelY         = 0U;
            s_SensorData.sideImpactFlag = 0x00U;
            s_StatusPending             = TRUE;
            break;
        case TEST_CMD_LED_RED_ONLY:
            s_State.deployed[AIRBAG_IDX_SIDE_L] = TRUE;
            s_StatusPending = TRUE;
            break;
        case TEST_CMD_LED_GREEN_ONLY:
            s_State.deployed[AIRBAG_IDX_CURTAIN_L] = TRUE;
            s_StatusPending = TRUE;
            break;
        case TEST_CMD_LED_BLUE_ONLY:
            s_State.deployed[AIRBAG_IDX_FRONTAL_L] = TRUE;
            s_StatusPending = TRUE;
            break;
        default: break;
    }
}

/*==================================================================================================
 * [CHANGE 3] ProcessInjectCmd — lenh inject qua CAN 0x401
 *
 *   Khac voi ProcessTestCmd (deploy truc tiep), ProcessInjectCmd
 *   GIA LAP dieu kien sensor de Run() tu quyet dinh deploy.
 *   Cho phep test toan bo luong logic: safing gate, crash detect, deploy.
 *
 *   data[0] = command byte
 *   data[1..4] = payload tuy chon (custom accel)
 *
 *   0x20  INJECT_CMD_ARM_SAFING    : dat s_SafingArmed=TRUE, lock override
 *   0x21  INJECT_CMD_DISARM_SAFING : dat s_SafingArmed=FALSE, giai phong override
 *   0x30  INJECT_CMD_FRONTAL       : inject accelX=2500mg (> 2000 threshold)
 *   0x31  INJECT_CMD_SIDE_L        : inject accelY=1800mg + sideFlag=LEFT
 *   0x32  INJECT_CMD_SIDE_R        : inject accelY=1800mg + sideFlag=RIGHT
 *   0x10  INJECT_CMD_CUSTOM_ACCEL  : data[1..2]=accelX, data[3..4]=accelY (big-endian)
 *   0x00  INJECT_CMD_CLEAR         : xoa accel inject, reset sideFlag
 *==================================================================================================*/
void AirbagLogic_ProcessInjectCmd(const uint8 *data)
{
    if (data == NULL_PTR) { return; }

    switch (data[0])
    {
        case INJECT_CMD_ARM_SAFING:
            s_SafingOverride     = TRUE;
            s_SafingArmed        = TRUE;
            s_State.safingStatus = 0x01U;
            s_StatusPending      = TRUE;
            break;

        case INJECT_CMD_DISARM_SAFING:
            s_SafingOverride     = FALSE;
            s_SafingArmed        = FALSE;
            s_State.safingStatus = 0x00U;
            s_StatusPending      = TRUE;
            break;

        case INJECT_CMD_FRONTAL:
            s_SensorData.accelX = (uint16)(THRESHOLD_FRONTAL_MG + 500U); /* 2500 mg */
            s_SensorData.accelY = 0U;
            break;

        case INJECT_CMD_SIDE_L:
            s_SensorData.accelX         = 0U;
            s_SensorData.accelY         = (uint16)(THRESHOLD_SIDE_MG + 300U); /* 1800 mg */
            s_SensorData.sideImpactFlag = 0x01U;
            break;

        case INJECT_CMD_SIDE_R:
            s_SensorData.accelX         = 0U;
            s_SensorData.accelY         = (uint16)(THRESHOLD_SIDE_MG + 300U);
            s_SensorData.sideImpactFlag = 0x02U;
            break;

        case INJECT_CMD_CUSTOM_ACCEL:
            /* Vi du: 10 09 C4 05 DC → accelX=0x09C4=2500mg, accelY=0x05DC=1500mg */
            s_SensorData.accelX = (uint16)(((uint16)data[1] << 8U) | (uint16)data[2]);
            s_SensorData.accelY = (uint16)(((uint16)data[3] << 8U) | (uint16)data[4]);
            break;

        case INJECT_CMD_CLEAR:
            s_SensorData.accelX         = 0U;
            s_SensorData.accelY         = 0U;
            s_SensorData.sideImpactFlag = 0x00U;
            /* Chi clear safing neu khong dang override */
            if (s_SafingOverride == FALSE)
            {
                s_SafingArmed        = FALSE;
                s_State.safingStatus = 0x00U;
            }
            break;

        default:
            break;
    }
}

/*==================================================================================================
 * Getters
 *==================================================================================================*/
const AirbagEcu_State_t*      AirbagLogic_GetState(void)      { return &s_State; }
const AirbagEcu_SensorData_t* AirbagLogic_GetSensorData(void) { return &s_SensorData; }
boolean AirbagLogic_IsStatusPending(void)                      { return s_StatusPending; }
void    AirbagLogic_ClearStatusPending(void)                   { s_StatusPending = FALSE; }
void    AirbagLogic_IncrementUptime(void)                      { s_State.uptime++; }

/*==================================================================================================
 * UpdateAccel
 *==================================================================================================*/
void AirbagLogic_UpdateAccel(uint16 accelX, uint16 accelY, uint16 accelZ, uint8 gyroStatus)
{
    volatile AirbagEcu_SensorData_t *p = &s_SensorData;
    p->accelX     = accelX;
    p->accelY     = accelY;
    p->accelZ     = accelZ;
    p->gyroStatus = gyroStatus;
    __asm volatile ("" ::: "memory");
}

/*==================================================================================================
 * UpdatePressure
 *==================================================================================================*/
void AirbagLogic_UpdatePressure(uint16 pressureLeft, uint16 pressureRight, uint8 sideImpactFlag)
{
    volatile AirbagEcu_SensorData_t *p = &s_SensorData;
    p->pressureLeft   = pressureLeft;
    p->pressureRight  = pressureRight;
    p->sideImpactFlag = sideImpactFlag;
    __asm volatile ("" ::: "memory");
}

/*==================================================================================================
 * UpdateSeat
 *==================================================================================================*/
void AirbagLogic_UpdateSeat(uint16 fsrDriver, uint16 fsrPassenger)
{
    volatile AirbagEcu_SensorData_t *p = &s_SensorData;
    uint8 occ = 0U;
    if (fsrDriver    > FSR402_OCCUPIED_THRESHOLD) { occ |= 0x01U; }
    if (fsrPassenger > FSR402_OCCUPIED_THRESHOLD) { occ |= 0x02U; }
    p->seatOccupancy = occ;
    __asm volatile ("" ::: "memory");
}

/*==================================================================================================
 * [CHANGE 2] UpdateSafing — them guard s_SafingOverride
 *
 * Neu inject cmd 0x20 da arm safing, main loop KHONG duoc ghi de.
 * Guard nay dam bao s_SafingArmed giu nguyen cho den khi:
 *   - Gui 0x401 → 0x21 (disarm), hoac
 *   - Gui 0x400 → 0xFF (reset toan bo)
 *==================================================================================================*/
void AirbagLogic_UpdateSafing(boolean safingArmed)
{
    /* [CHANGE 2] Neu dang inject override thi bo qua gia tri tu sensor vat ly */
    if (s_SafingOverride == TRUE) { return; }

    s_SafingArmed        = safingArmed;
    s_State.safingStatus = safingArmed ? 0x01U : 0x00U;
    __asm volatile ("" ::: "memory");
}

/*==================================================================================================
 * NotifyCrash — legacy API
 *==================================================================================================*/
void AirbagLogic_NotifyCrash(boolean crashFrontal, boolean crashSide, boolean crashVertical)
{
    (void)crashFrontal;
    (void)crashSide;
    (void)crashVertical;
}
