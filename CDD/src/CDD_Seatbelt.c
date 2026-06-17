/*==================================================================================================
 * CDD_Seatbelt.c
 * Read 2 GPIO inputs (PTC12, PTC13) for seatbelt buckle status.
 * Active LOW with internal pull-up; Port tool has configured pins.
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_Seatbelt.h"
#include "Dio.h"

#define SEATBELT_BUCKLED        (STD_LOW)
#define SEATBELT_OPEN           (STD_HIGH)

#define SEATBELT_BIT_DRIVER     (0x01U)
#define SEATBELT_BIT_PASSENGER  (0x02U)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/* No static functions */

/*******************************************************************************
 * Variables
 ******************************************************************************/

/* No file-scope variables */

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Initialize seatbelt CDD. Port tool already configured pins.
 */
void CDD_Seatbelt_Init(void)
{
    /* Intentionally empty */
}

/*
 * @brief  Read driver seatbelt buckle state (PTC12).
 */
boolean CDD_Seatbelt_IsDriverBuckled(void)
{
    boolean       result = FALSE;
    Dio_LevelType level  = STD_HIGH;

    level = Dio_ReadChannel(DioConf_DioChannel_Seatbelt_Driver);

    if (level == SEATBELT_BUCKLED)
    {
        result = TRUE;
    }

    return result;
}

/*
 * @brief  Read passenger seatbelt buckle state (PTC13).
 */
boolean CDD_Seatbelt_IsPassengerBuckled(void)
{
    boolean       result = FALSE;
    Dio_LevelType level  = STD_HIGH;

    level = Dio_ReadChannel(DioConf_DioChannel_Seatbelt_Passenger);

    if (level == SEATBELT_BUCKLED)
    {
        result = TRUE;
    }

    return result;
}

/*
 * @brief  Get bitmask of buckle status: bit0=Driver, bit1=Passenger.
 */
uint8 CDD_Seatbelt_GetStatus(void)
{
    uint8 status = 0x00U;

    if (CDD_Seatbelt_IsDriverBuckled() == TRUE)
    {
        status |= SEATBELT_BIT_DRIVER;
    }

    if (CDD_Seatbelt_IsPassengerBuckled() == TRUE)
    {
        status |= SEATBELT_BIT_PASSENGER;
    }

    return status;
}
