#ifndef AIRBAG_DEPLOY_H
#define AIRBAG_DEPLOY_H

#include "Std_Types.h"
#include "AirbagLogic.h"

void AirbagDeploy_Init(void);
void AirbagDeploy_Run(void);
void AirbagDeploy_SetLed(uint8 index, boolean state);
void AirbagDeploy_AllOff(void);

#endif

