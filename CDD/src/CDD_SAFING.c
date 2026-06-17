/*==================================================================================================
 * CDD_Safing.c
 * Safing switch driver - simple Dio_ReadChannel wrapper.
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_Safing.h"
#include "Dio.h"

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
 * @brief  Initialize the safing module.
 *         Dio_Init() is called separately by the application;
 *         no additional setup required here.
 */
void CDD_Safing_Init(void)
{
    /* Intentionally empty - kept for pattern consistency with other CDDs */
}

/*
 * @brief  Read the safing switch state.
 *         STD_LOW  = COM connected to GND (slide LEFT)  -> ARMED  -> TRUE
 *         STD_HIGH = COM floating (slide RIGHT)         -> SAFE   -> FALSE
 */
boolean CDD_Safing_IsArmed(void)
{
    boolean       result = FALSE;
    Dio_LevelType level  = STD_HIGH;

    level = Dio_ReadChannel(CDD_SAFING_DIO_CHANNEL);

    if (level == STD_LOW)
    {
        result = TRUE;
    }

    return result;
}
