/*==================================================================================================
 * AirbagLogic.c
 * Crash detection algorithm + suppress logic + sensor data + injection.
 *
 * Deploy decision:
 *   ADXL accel (electronic) AND Safing switch (mechanical) -> Deploy
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "AirbagLogic.h"

#define BIT0_MASK               (0x01U)
#define BIT1_MASK               (0x02U)
#define BIT7_ACTIVE             (0x80U)

#define DEFAULT_PRESSURE_HPA    (1013U)
#define BELT_BOTH_ON            (0x03U)

#define SEVERITY_FRONTAL        (850U)
#define SEVERITY_SIDE           (620U)
#define SEVERITY_ROLLOVER       (1000U)

#define CRASH_NONE              (0U)
#define CRASH_FRONTAL           (1U)
#define CRASH_SIDE_LEFT         (2U)
#define CRASH_SIDE_RIGHT        (3U)

#define INJECT_DATA_LEN         (8U)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void    ResetDeployFlags(void);
static boolean ShouldDeployPassenger(void);
static void    TriggerFrontal(boolean bothSides, uint16 severity);
static void    TriggerSide(boolean isLeft, uint16 severity);
static void    TriggerRollover(void);
static uint8   CrashDetect(void);
static uint16  AbsSint16(sint16 value);

/*******************************************************************************
 * Variables
 ******************************************************************************/

static AirbagEcu_State_t      s_State;
static AirbagEcu_SensorData_t s_SensorData;
static volatile boolean       s_StatusPending = FALSE;
static volatile boolean       s_SafingArmed   = FALSE;

/* Injection state - simulate sensors when no hardware available */
static volatile boolean s_InjOccupantOn = FALSE;
static volatile sint16  s_InjAccelX     = 0;
static volatile sint16  s_InjAccelY     = 0;
static volatile uint8   s_InjSideFlag   = 0U;

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Compute absolute value of sint16 as uint16.
 */
static uint16 AbsSint16(sint16 value)
{
    uint16 result = 0U;

    if (value < (sint16)0)
    {
        result = (uint16)(-value);
    }
    else
    {
        result = (uint16)value;
    }

    return result;
}

/*
 * @brief  Reset all deploy flags and return state to NORMAL.
 */
static void ResetDeployFlags(void)
{
    uint8 i = 0U;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        s_State.deployed[i] = FALSE;
    }
    s_State.triggerSource = AIRBAG_TRIGGER_NONE;
    s_State.crashSeverity = 0U;
    s_State.systemState   = AIRBAG_STATE_NORMAL;
    s_State.safingStatus  = 0x00U;
}

/*
 * @brief  Check if passenger airbag should deploy.
 *         Suppress logic: passenger seat occupied AND belt fastened.
 */
static boolean ShouldDeployPassenger(void)
{
    boolean seatOccupied = FALSE;
    boolean beltOn       = FALSE;
    boolean result       = FALSE;

    seatOccupied = (boolean)((s_SensorData.seatOccupancy  & BIT1_MASK) != 0U);
    beltOn       = (boolean)((s_SensorData.seatbeltStatus & BIT1_MASK) != 0U);

    if ((seatOccupied == TRUE) && (beltOn == TRUE))
    {
        result = TRUE;
    }

    return result;
}

/*
 * @brief  Trigger frontal airbag deploy.
 */
static void TriggerFrontal(boolean bothSides, uint16 severity)
{
    s_State.deployed[AIRBAG_IDX_FRONTAL_L] = TRUE;

    if (bothSides == TRUE)
    {
        s_State.deployed[AIRBAG_IDX_FRONTAL_R] = ShouldDeployPassenger();
    }
    else
    {
        s_State.deployed[AIRBAG_IDX_FRONTAL_R] = FALSE;
    }

    s_State.triggerSource = AIRBAG_TRIGGER_FRONTAL;
    s_State.crashSeverity = severity;
    s_State.deployCounter++;
    s_State.systemState   = AIRBAG_STATE_POSTCRASH;
    s_StatusPending       = TRUE;
}

/*
 * @brief  Trigger side airbag deploy (left or right).
 */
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

/*
 * @brief  Trigger rollover - deploy all airbags.
 */
static void TriggerRollover(void)
{
    uint8 i = 0U;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        s_State.deployed[i] = TRUE;
    }
    s_State.triggerSource = AIRBAG_TRIGGER_ROLLOVER;
    s_State.crashSeverity = SEVERITY_ROLLOVER;
    s_State.deployCounter++;
    s_State.systemState   = AIRBAG_STATE_POSTCRASH;
    s_StatusPending       = TRUE;
}

/*
 * @brief  Detect crash type from accel data.
 * @return CRASH_NONE / CRASH_FRONTAL / CRASH_SIDE_LEFT / CRASH_SIDE_RIGHT.
 */
static uint8 CrashDetect(void)
{
    uint16 axAbs  = 0U;
    uint16 ayAbs  = 0U;
    uint8  result = CRASH_NONE;

    axAbs = AbsSint16(s_SensorData.accelX);
    ayAbs = AbsSint16(s_SensorData.accelY);

    if (axAbs > THRESHOLD_FRONTAL_MG)
    {
        result = CRASH_FRONTAL;
    }
    else if (ayAbs > THRESHOLD_SIDE_MG)
    {
        if ((s_SensorData.sideImpactFlag & BIT0_MASK) != 0U)
        {
            result = CRASH_SIDE_LEFT;
        }
        else if ((s_SensorData.sideImpactFlag & BIT1_MASK) != 0U)
        {
            result = CRASH_SIDE_RIGHT;
        }
        else
        {
            result = CRASH_SIDE_LEFT;
        }
    }
    else
    {
        result = CRASH_NONE;
    }

    return result;
}

/*
 * @brief  Initialize logic module.
 */
void AirbagLogic_Init(void)
{
    uint8 i = 0U;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        s_State.deployed[i] = FALSE;
    }
    s_State.triggerSource = AIRBAG_TRIGGER_NONE;
    s_State.crashSeverity = 0U;
    s_State.safingStatus  = 0x00U;
    s_State.deployCounter = 0U;
    s_State.systemState   = AIRBAG_STATE_NORMAL;
    s_State.faultCode     = AIRBAG_FAULT_NONE;
    s_State.dtcActive     = 0x00U;
    s_State.ignCycleCount = 1U;
    s_State.uptime        = 0U;

    s_SensorData.accelX         = 0;
    s_SensorData.accelY         = 0;
    s_SensorData.accelZ         = 0;
    s_SensorData.gyroStatus     = 0x00U;
    s_SensorData.pressureLeft   = DEFAULT_PRESSURE_HPA;
    s_SensorData.pressureRight  = DEFAULT_PRESSURE_HPA;
    s_SensorData.sideImpactFlag = 0x00U;
    s_SensorData.pressureSide   = DEFAULT_PRESSURE_HPA;
    s_SensorData.seatOccupancy  = 0x00U;
    s_SensorData.seatbeltStatus = BELT_BOTH_ON;

    s_StatusPending = FALSE;
    s_SafingArmed   = FALSE;

    s_InjOccupantOn = FALSE;
    s_InjAccelX     = 0;
    s_InjAccelY     = 0;
    s_InjSideFlag   = 0U;
}

/*
 * @brief  State machine - executed every 10ms.
 *         Detect crash from accel and deploy if safing armed.
 */
void AirbagLogic_Run(void)
{
    uint8 crashType = CRASH_NONE;

    if (s_State.systemState != AIRBAG_STATE_POSTCRASH)
    {
        crashType = CrashDetect();

        if (crashType != CRASH_NONE)
        {
            if (s_SafingArmed == FALSE)
            {
                /* Crash detected but safing not armed - block false trigger */
                s_State.systemState = AIRBAG_STATE_WARNING;
                s_State.faultCode   = AIRBAG_FAULT_NONE;
                s_StatusPending     = TRUE;
            }
            else
            {
                s_State.safingStatus = 0x01U;

                switch (crashType)
                {
                    case CRASH_FRONTAL:
                        TriggerFrontal(ShouldDeployPassenger(),
                                       AbsSint16(s_SensorData.accelX));
                        break;

                    case CRASH_SIDE_LEFT:
                        TriggerSide(TRUE, AbsSint16(s_SensorData.accelY));
                        break;

                    case CRASH_SIDE_RIGHT:
                        TriggerSide(FALSE, AbsSint16(s_SensorData.accelY));
                        break;

                    default:
                        /* No action */
                        break;
                }
            }
        }
    }
}

/*
 * @brief  Process test commands from CAN 0x400.
 */
void AirbagLogic_ProcessTestCmd(uint8 cmd)
{
    switch (cmd)
    {
        case TEST_CMD_FRONTAL_DRIVER:
            TriggerFrontal(FALSE, SEVERITY_FRONTAL);
            break;

        case TEST_CMD_FRONTAL_BOTH:
            TriggerFrontal(TRUE, SEVERITY_FRONTAL);
            break;

        case TEST_CMD_SIDE_LEFT:
            TriggerSide(TRUE, SEVERITY_SIDE);
            break;

        case TEST_CMD_SIDE_RIGHT:
            TriggerSide(FALSE, SEVERITY_SIDE);
            break;

        case TEST_CMD_ROLLOVER:
            TriggerRollover();
            break;

        case TEST_CMD_RESET:
            ResetDeployFlags();
            s_StatusPending = TRUE;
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

        default:
            /* No action */
            break;
    }
}

/*
 * @brief  Process injection command from CAN 0x401.
 *         Simulate sensor data when hardware is not available.
 */
void AirbagLogic_ProcessInjectCmd(const uint8 *data)
{
    uint8  cmd = 0U;
    uint16 ax  = 0U;
    uint16 ay  = 0U;

    if (data != NULL_PTR)
    {
        cmd = data[0];

        switch (cmd)
        {
            case INJECT_CMD_CLEAR:
                s_InjAccelX   = 0;
                s_InjAccelY   = 0;
                s_InjSideFlag = 0U;
                break;

            case INJECT_CMD_CUSTOM_ACCEL:
                ax = ((uint16)data[1] << 8U) | (uint16)data[2];
                ay = ((uint16)data[3] << 8U) | (uint16)data[4];
                s_InjAccelX = (sint16)ax;
                s_InjAccelY = (sint16)ay;
                AirbagLogic_UpdateAccel(s_InjAccelX, s_InjAccelY, 0, 0U);
                break;

            case INJECT_CMD_ARM_SAFING:
                AirbagLogic_UpdateSafing(TRUE);
                break;

            case INJECT_CMD_DISARM_SAFING:
                AirbagLogic_UpdateSafing(FALSE);
                break;

            case INJECT_CMD_FRONTAL:
                s_InjAccelX = (sint16)2500;
                s_InjAccelY = (sint16)0;
                AirbagLogic_UpdateAccel(s_InjAccelX, s_InjAccelY, 0, 0U);
                break;

            case INJECT_CMD_SIDE_L:
                s_InjAccelX   = (sint16)0;
                s_InjAccelY   = (sint16)1800;
                s_InjSideFlag = BIT0_MASK;
                AirbagLogic_UpdateAccel(s_InjAccelX, s_InjAccelY, 0, 0U);
                AirbagLogic_UpdatePressure(DEFAULT_PRESSURE_HPA,
                                           DEFAULT_PRESSURE_HPA,
                                           s_InjSideFlag);
                break;

            case INJECT_CMD_SIDE_R:
                s_InjAccelX   = (sint16)0;
                s_InjAccelY   = (sint16)1800;
                s_InjSideFlag = BIT1_MASK;
                AirbagLogic_UpdateAccel(s_InjAccelX, s_InjAccelY, 0, 0U);
                AirbagLogic_UpdatePressure(DEFAULT_PRESSURE_HPA,
                                           DEFAULT_PRESSURE_HPA,
                                           s_InjSideFlag);
                break;

            case INJECT_CMD_OCCUPANT_ON:
                s_InjOccupantOn = TRUE;
                s_SensorData.seatOccupancy  = (BIT0_MASK | BIT1_MASK);
                s_SensorData.seatbeltStatus = BELT_BOTH_ON;
                break;

            case INJECT_CMD_OCCUPANT_OFF:
                s_InjOccupantOn = FALSE;
                break;

            default:
                /* No action */
                break;
        }
    }
}

/*
 * @brief  Get pointer to ECU state.
 */
const AirbagEcu_State_t *AirbagLogic_GetState(void)
{
    return &s_State;
}

/*
 * @brief  Get pointer to sensor data.
 */
const AirbagEcu_SensorData_t *AirbagLogic_GetSensorData(void)
{
    return &s_SensorData;
}

/*
 * @brief  Check status pending flag.
 */
boolean AirbagLogic_IsStatusPending(void)
{
    return s_StatusPending;
}

/*
 * @brief  Clear status pending flag.
 */
void AirbagLogic_ClearStatusPending(void)
{
    s_StatusPending = FALSE;
}

/*
 * @brief  Increment uptime counter.
 */
void AirbagLogic_IncrementUptime(void)
{
    s_State.uptime++;
}

/*
 * @brief  Update accel + gyro status from main.
 */
void AirbagLogic_UpdateAccel(sint16 accelX, sint16 accelY, sint16 accelZ,
                             uint8 gyroStatus)
{
    volatile AirbagEcu_SensorData_t *p = &s_SensorData;

    p->accelX     = accelX;
    p->accelY     = accelY;
    p->accelZ     = accelZ;
    p->gyroStatus = gyroStatus;

    __asm volatile ("" ::: "memory");
}

/*
 * @brief  Update pressure data from main.
 */
void AirbagLogic_UpdatePressure(uint16 pressureLeft, uint16 pressureRight,
                                uint8 sideImpactFlag)
{
    volatile AirbagEcu_SensorData_t *p = &s_SensorData;

    p->pressureLeft   = pressureLeft;
    p->pressureRight  = pressureRight;
    p->sideImpactFlag = sideImpactFlag;

    __asm volatile ("" ::: "memory");
}

/*
 * @brief  Update seat occupancy from main.
 *         If injection override active, skip FSR update.
 */
void AirbagLogic_UpdateSeat(uint16 fsrDriver, uint16 fsrPassenger)
{
    volatile AirbagEcu_SensorData_t *p   = &s_SensorData;
    uint8                            occ = 0U;

    if (s_InjOccupantOn == FALSE)
    {
        if (fsrDriver > FSR402_OCCUPIED_THRESHOLD)
        {
            occ |= BIT0_MASK;
        }
        if (fsrPassenger > FSR402_OCCUPIED_THRESHOLD)
        {
            occ |= BIT1_MASK;
        }
        p->seatOccupancy = occ;

        __asm volatile ("" ::: "memory");
    }
}

/*
 * @brief  Update safing switch state.
 */
void AirbagLogic_UpdateSafing(boolean safingArmed)
{
    s_SafingArmed = safingArmed;

    if (safingArmed == TRUE)
    {
        s_State.safingStatus = 0x01U;
    }
    else
    {
        s_State.safingStatus = 0x00U;
    }

    __asm volatile ("" ::: "memory");
}

/*
 * @brief  Update seatbelt status.
 */
void AirbagLogic_UpdateSeatbelt(uint8 seatbeltStatus)
{
    if (s_InjOccupantOn == FALSE)
    {
        s_SensorData.seatbeltStatus = seatbeltStatus;
        __asm volatile ("" ::: "memory");
    }
}

/*
 * @brief  Legacy crash notify API.
 */
void AirbagLogic_NotifyCrash(boolean crashFrontal, boolean crashSide,
                             boolean crashVertical)
{
    (void)crashFrontal;
    (void)crashSide;
    (void)crashVertical;
}
