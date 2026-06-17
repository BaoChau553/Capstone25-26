/*==================================================================================================
 * AirbagDeploy.h
 * GPIO LED control representing 6 airbags.
 *==================================================================================================*/
#ifndef _AIRBAG_DEPLOY_H_
#define _AIRBAG_DEPLOY_H_

#include "Std_Types.h"
#include "AirbagLogic.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* No public macros */

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize all airbag LEDs to OFF state.
 */
void AirbagDeploy_Init(void);

/*
 * @brief  Synchronize LED outputs with current deploy state.
 *         Reads state from AirbagLogic_GetState() and updates each GPIO.
 */
void AirbagDeploy_Run(void);

/*
 * @brief  Manually set a specific airbag LED.
 * @param  index  Airbag index (0..AIRBAG_COUNT-1).
 * @param  state  TRUE to turn ON, FALSE to turn OFF.
 */
void AirbagDeploy_SetLed(uint8 index, boolean state);

/*
 * @brief  Turn off all airbag LEDs unconditionally.
 */
void AirbagDeploy_AllOff(void);

#endif /* _AIRBAG_DEPLOY_H_ */
