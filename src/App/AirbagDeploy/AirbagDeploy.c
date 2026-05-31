/*==================================================================================================
 * AirbagDeploy.c
 * Điều khiển LED GPIO tượng trưng cho 6 túi khí
 *
 * Mapping hiện tại (3 LED RGB trên bo S32K144EVB):
 *   LED 0 = Frontal L  → PTD0  (RGB BLUE)   — có phần cứng
 *   LED 1 = Frontal R  → stub  (skip)        — chưa có phần cứng
 *   LED 2 = Side L     → PTD15 (RGB RED)     — có phần cứng
 *   LED 3 = Side R     → stub  (skip)        — chưa có phần cứng
 *   LED 4 = Curtain L  → PTD16 (RGB GREEN)   — có phần cứng
 *   LED 5 = Curtain R  → stub  (skip)        — chưa có phần cứng
 *
 * FIX: Stub pins KHÔNG còn trỏ về cùng channel với pin thật.
 *      Thay vào đó dùng flag s_LedValid[] để bỏ qua các index chưa có HW.
 *      Khi gắn LED ngoài: set s_LedValid[1/3/5] = TRUE và điền DioChannel tương ứng.
 *==================================================================================================*/
#include "AirbagDeploy.h"
#include "Dio.h"

/*==================================================================================================
 * Pin mapping
 *==================================================================================================*/
#define LED_ON    STD_LOW    /* Active LOW */
#define LED_OFF   STD_HIGH

/* Lookup table — index = AIRBAG_IDX_xxx */
static const Dio_ChannelType s_LedPins[AIRBAG_COUNT] = {
    DioConf_DioChannel_LED_Frontal_L,   /* 0 = Frontal L → PTD0  */
    DioConf_DioChannel_LED_Frontal_L,   /* 1 = Frontal R → stub (KHÔNG dùng, xem valid) */
    DioConf_DioChannel_LED_Side_L,      /* 2 = Side L    → PTD15 */
    DioConf_DioChannel_LED_Side_L,      /* 3 = Side R    → stub */
    DioConf_DioChannel_LED_Curtain_L,   /* 4 = Curtain L → PTD16 */
    DioConf_DioChannel_LED_Curtain_L,   /* 5 = Curtain R → stub */
};

/*
 * s_LedValid[i] = TRUE  → có phần cứng, cho phép ghi DIO
 * s_LedValid[i] = FALSE → stub, bỏ qua, tránh ghi đè pin thật
 * TODO: đặt TRUE khi gắn LED ngoài cho index 1, 3, 5
 */
static const boolean s_LedValid[AIRBAG_COUNT] = {
    TRUE,   /* 0 = Frontal L — PTD0  */
    FALSE,  /* 1 = Frontal R — chưa có HW */
    TRUE,   /* 2 = Side L    — PTD15 */
    FALSE,  /* 3 = Side R    — chưa có HW */
    TRUE,   /* 4 = Curtain L — PTD16 */
    FALSE,  /* 5 = Curtain R — chưa có HW */
};

/*==================================================================================================
 * Public API
 *==================================================================================================*/
void AirbagDeploy_Init(void)
{
    AirbagDeploy_AllOff();
}

void AirbagDeploy_Run(void)
{
    const AirbagEcu_State_t *pState = AirbagLogic_GetState();
    uint8 i;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (s_LedValid[i] == FALSE) { continue; }  /* bỏ qua stub */

        Dio_WriteChannel(
            s_LedPins[i],
            (pState->deployed[i] == TRUE) ? LED_ON : LED_OFF
        );
    }
}

void AirbagDeploy_SetLed(uint8 index, boolean state)
{
    if ((index < AIRBAG_COUNT) && (s_LedValid[index] == TRUE))
    {
        Dio_WriteChannel(s_LedPins[index], state ? LED_ON : LED_OFF);
    }
}

void AirbagDeploy_AllOff(void)
{
    uint8 i;

    for (i = 0U; i < AIRBAG_COUNT; i++)
    {
        if (s_LedValid[i] == FALSE) { continue; }
        Dio_WriteChannel(s_LedPins[i], LED_OFF);
    }
}
