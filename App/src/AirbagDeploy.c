/*==================================================================================================
 * AirbagDeploy.c
 * GPIO LED control for 6 airbag indicators.
 *
 * Phase 2 (external LEDs on PTA6/7, PTB14-17): pin mapping below.
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "AirbagDeploy.h"
#include "Dio.h"

#define LED_ON              (STD_HIGH)
#define LED_OFF             (STD_LOW)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/* No static functions */

/*******************************************************************************
 * Variables
 ******************************************************************************/

/*
 * LED channel mapping:
 *   index 0 = Frontal Left   PTA6
 *   index 1 = Frontal Right  PTA7
 *   index 2 = Side Left      PTB14
 *   index 3 = Side Right     PTB15
 *   index 4 = Curtain Left   PTB16
 *   index 5 = Curtain Right  PTB17
 */
static const Dio_ChannelType s_LedPins[AIRBAG_COUNT] =
{
    DioConf_DioChannel_LED_Frontal_L,
    DioConf_DioChannel_LED_Frontal_R,
    DioConf_DioChannel_LED_Side_L,
    DioConf_DioChannel_LED_Side_R,
    DioConf_DioChannel_LED_Curtain_L,
    DioConf_DioChannel_LED_Curtain_R
};

static const boolean s_LedValid[AIRBAG_COUNT] =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Initialize all LEDs to OFF.
 */
void AirbagDeploy_Init(void)
{
    AirbagDeploy_AllOff();
}

/*
 * @brief  Update LED outputs based on current deploy state.
 */
void AirbagDeploy_Run(void)
{
    const AirbagEcu_State_t *pState = NULL_PTR;
    Dio_LevelType            level  = LED_OFF;
    uint8                    i      = 0U;

    pState = AirbagLogic_GetState();

    if (pState != NULL_PTR)
    {
        for (i = 0U; i < AIRBAG_COUNT; i++)
        {
            if (s_LedValid[i] == TRUE)
            {
                level = (pState->deployed[i] == TRUE) ? LED_ON : LED_OFF;
                Dio_WriteChannel(s_LedPins[i], level);
            }
        }
    }
}

/*
 * @brief  Set a specific LED state.
 */
void AirbagDeploy_SetLed(uint8 index, boolean state)
{
    Dio_LevelType level = LED_OFF;

    if (index < AIRBAG_COUNT)
    {
        if (s_LedValid[index] == TRUE)
        {
            level = (state == TRUE) ? LED_ON : LED_OFF;
            Dio_WriteChannel(s_LedPins[index], level);
        }
    }
}

/*
 * @brief  Turn off all LEDs.
 */
void AirbagDeploy_AllOff(void)
{
    uint8 i = 0U;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (s_LedValid[i] == TRUE)
        {
            Dio_WriteChannel(s_LedPins[i], LED_OFF);
        }
    }
}
