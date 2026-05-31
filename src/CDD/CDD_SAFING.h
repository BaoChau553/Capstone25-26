/*==================================================================================================
 * CDD_Safing.h
 *
 * Safing switch (mechanical inertia-switch simulation)
 *
 * Hardware:
 *   SS12D10 slide switch (SPDT 3-pin):
 *     Pin 1 (LEFT terminal)  -> GND
 *     Pin 2 (COM, middle)    -> PTD17 (GPIO input, internal pull-up)
 *     Pin 3 (RIGHT terminal) -> not connected
 *
 *   Slide LEFT  -> COM-GND noi  -> GPIO = LOW  -> SAFING ARMED (bi van ra)
 *   Slide RIGHT -> COM float    -> GPIO = HIGH -> SAFING SAFE  (bi nam yen)
 *
 * Concept:
 *   Mo phong "rolling ball inertia switch" co dien trong ECU airbag co.
 *   Cung cap 1 nguon thong tin KHAC CHAT voi accel sensor dien tu,
 *   tao redundancy that su (mechanical vs electronic).
 *
 *   Deploy decision = ADXL_crash AND Safing_armed
 *==================================================================================================*/
#ifndef CDD_SAFING_H
#define CDD_SAFING_H

#include "Std_Types.h"

/* Pin Dio identifier - chinh sua neu dung GPIO khac */
#define CDD_SAFING_DIO_CHANNEL    DioConf_DioChannel_DioChannel_Safing

/*==================================================================================================
 * Public API
 *==================================================================================================*/

/*
 * Init: khong can gi vi Dio_Init() da goi tu Port/Dio standard init.
 * Ham nay chi de tuong thich pattern voi cac CDD khac.
 */
void CDD_Safing_Init(void);

/*
 * Doc trang thai cong tac safing.
 *
 *   TRUE  = ARMED (gat sang trai, COM-GND noi, mo phong bi van ra)
 *   FALSE = SAFE  (gat sang phai, COM float, mo phong bi nam yen)
 */
boolean CDD_Safing_IsArmed(void);

#endif /* CDD_SAFING_H */
