/*==================================================================================================
 * CDD_Safing.h
 * Safing switch driver (mechanical inertia-switch simulation).
 *
 * Hardware:
 *   SS12D10 SPDT slide switch (3-pin):
 *     Pin 1 (LEFT terminal)  -> GND
 *     Pin 2 (COM, middle)    -> PTD17 (GPIO input, internal pull-up)
 *     Pin 3 (RIGHT terminal) -> not connected
 *
 *   Slide LEFT  -> COM-GND connected -> GPIO LOW  -> SAFING ARMED
 *   Slide RIGHT -> COM floating      -> GPIO HIGH -> SAFING SAFE
 *
 * Concept:
 *   Simulates the "rolling ball inertia switch" of legacy airbag ECUs.
 *   Provides a mechanical confirmation independent of the electronic
 *   accelerometer - true redundancy across two different sensor types.
 *
 *   Deploy decision = ADXL_crash AND Safing_armed
 *==================================================================================================*/
#ifndef _CDD_SAFING_H_
#define _CDD_SAFING_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#define CDD_SAFING_DIO_CHANNEL      (DioConf_DioChannel_DioChannel_Safing)

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize the safing module.
 *         No setup required since Dio_Init() is called by Port_Init().
 */
void CDD_Safing_Init(void);

/*
 * @brief  Read safing switch state.
 * @return TRUE  if armed (slide LEFT, COM-GND closed, inertia ball tripped).
 *         FALSE if safe  (slide RIGHT, COM floating, ball seated).
 */
boolean CDD_Safing_IsArmed(void);

#endif /* _CDD_SAFING_H_ */
