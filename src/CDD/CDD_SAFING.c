/*==================================================================================================
 * CDD_Safing.c
 *==================================================================================================*/
#include "CDD_Safing.h"
#include "Dio.h"

void CDD_Safing_Init(void)
{
    /* Khong can gi - Dio_Init() da goi sau Port_Init() o main */
}

boolean CDD_Safing_IsArmed(void)
{
    /*
     * Doc gia tri Dio:
     *   STD_LOW  = gat sang trai = COM-GND noi  = SAFING ARMED   -> return TRUE
     *   STD_HIGH = gat sang phai = COM float    = SAFING SAFE    -> return FALSE
     */
    Dio_LevelType lv = Dio_ReadChannel(CDD_SAFING_DIO_CHANNEL);
    return (boolean)(lv == STD_LOW);
}
