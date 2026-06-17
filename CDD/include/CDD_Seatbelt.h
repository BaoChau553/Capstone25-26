/*==================================================================================================
 * CDD_Seatbelt.h
 * Driver for seatbelt buckle switch (using 2 onboard buttons on S32K144EVB).
 *
 * Hardware:
 *   PTC12 - DioConf_DioChannel_Seatbelt_Driver    - Active LOW
 *   PTC13 - DioConf_DioChannel_Seatbelt_Passenger - Active LOW
 *
 * Logic:
 *   Button released (not buckled) -> GPIO pull-up HIGH -> not buckled
 *   Button pressed (buckled)      -> GPIO LOW          -> buckled
 *
 * GetStatus() returns bitmask:
 *   bit0 = Driver    (0x01)
 *   bit1 = Passenger (0x02)
 *==================================================================================================*/
#ifndef _CDD_SEATBELT_H_
#define _CDD_SEATBELT_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* No public macros */

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize the seatbelt CDD.
 *         No setup required; Port tool has configured pin direction and pull-up.
 */
void CDD_Seatbelt_Init(void);

/*
 * @brief  Get seatbelt status as bitmask.
 * @return bit0=Driver(0x01), bit1=Passenger(0x02).
 */
uint8 CDD_Seatbelt_GetStatus(void);

/*
 * @brief  Check driver seatbelt buckled state.
 */
boolean CDD_Seatbelt_IsDriverBuckled(void);

/*
 * @brief  Check passenger seatbelt buckled state.
 */
boolean CDD_Seatbelt_IsPassengerBuckled(void);

#endif /* _CDD_SEATBELT_H_ */
