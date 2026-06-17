/*==================================================================================================
 * CDD_FSR402.c
 * FSR402 force sensor driver. Polling mode via direct ADC1 register access.
 *
 * Hardware mapping:
 *   DRIVER    -> ADC1 SE8 / PTB13
 *   PASSENGER -> ADC1 SE7 / PTB12
 *==================================================================================================*/

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#include "CDD_FSR402.h"
#include "Adc.h"
#include "Adc_Cfg.h"
#include "Adc_CfgDefines.h"
#include "S32K144_ADC.h"

/* ADC channel select values for SC1 register */
#define CDD_FSR402_ADC_CHAN_SE8         (8U)
#define CDD_FSR402_ADC_CHAN_SE7         (7U)

/* ADC1 register bit masks */
#define CDD_FSR402_SC1_ADCH_MASK        (0x1FU)
#define CDD_FSR402_SC1_COCO_MASK        (0x80U)
#define CDD_FSR402_SC2_ADTRG_MASK       (0x40U)

/* 12-bit result mask */
#define CDD_FSR402_RESULT_12BIT_MASK    (0x0FFFU)

/* ADC1 SC1[0] index */
#define CDD_FSR402_SC1_IDX              (0U)
#define CDD_FSR402_R_IDX                (0U)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static uint16 CDD_FSR402_ReadRegister(uint8 channel);

extern void Adc_Ipw_Adc0EndConversionNotification(uint8 ControlChanIdx);

/*******************************************************************************
 * Variables
 ******************************************************************************/

static boolean s_Initialized = FALSE;

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * @brief  Trigger software conversion on ADC1 and read result register.
 *         Bypasses MCAL to avoid IRQ dependency.
 *
 * @param  channel  ADC input channel number.
 * @return 12-bit ADC result, or 0 on timeout.
 */
static uint16 CDD_FSR402_ReadRegister(uint8 channel)
{
    uint32 timeout = CDD_FSR402_CONV_TIMEOUT;
    uint16 result  = 0U;

    /* Write channel selection to SC1A (AIEN=0, DIFF=0, channel) */
    IP_ADC1->SC1[CDD_FSR402_SC1_IDX] = (uint32)(channel & CDD_FSR402_SC1_ADCH_MASK);

    /* Poll COCO bit until conversion complete or timeout */
    while (((IP_ADC1->SC1[CDD_FSR402_SC1_IDX] & CDD_FSR402_SC1_COCO_MASK) == 0U)
           && (timeout > 0U))
    {
        timeout--;
    }

    result = (uint16)(IP_ADC1->R[CDD_FSR402_R_IDX] & CDD_FSR402_RESULT_12BIT_MASK);

    return result;
}

/*
 * @brief  Initialize the FSR402 CDD.
 *         Sets ADC1 to software trigger mode.
 */
void CDD_FSR402_Init(void)
{
    IP_ADC1->SC2 = (IP_ADC1->SC2 & ~CDD_FSR402_SC2_ADTRG_MASK);

    s_Initialized = TRUE;
}

/*
 * @brief  De-initialize the FSR402 CDD.
 */
void CDD_FSR402_DeInit(void)
{
    Adc_DeInit();
    s_Initialized = FALSE;
}

/*
 * @brief  Read raw ADC value from specified FSR402 sensor.
 */
CDD_FSR402_StatusType CDD_FSR402_GetRaw(CDD_FSR402_SensorId sensorId,
                                         uint16 *pRawValue)
{
    CDD_FSR402_StatusType result   = CDD_FSR402_OK;
    uint8                 channel  = 0U;

    if (s_Initialized == FALSE)
    {
        result = CDD_FSR402_NOT_INIT;
    }
    else if (pRawValue == NULL_PTR)
    {
        result = CDD_FSR402_ERROR;
    }
    else if ((uint8)sensorId > (uint8)CDD_FSR402_SENSOR_PASSENGER)
    {
        result = CDD_FSR402_ERROR;
    }
    else
    {
        if (sensorId == CDD_FSR402_SENSOR_DRIVER)
        {
            channel = CDD_FSR402_ADC_CHAN_SE8;
        }
        else
        {
            channel = CDD_FSR402_ADC_CHAN_SE7;
        }

        *pRawValue = CDD_FSR402_ReadRegister(channel);

        result = CDD_FSR402_OK;
    }

    return result;
}

/*
 * @brief  Check whether a seat is occupied based on ADC threshold.
 */
boolean CDD_FSR402_IsOccupied(CDD_FSR402_SensorId sensorId, uint16 threshold)
{
    boolean result = FALSE;
    uint16  raw    = 0U;

    if (CDD_FSR402_GetRaw(sensorId, &raw) == CDD_FSR402_OK)
    {
        if (raw > threshold)
        {
            result = TRUE;
        }
    }

    return result;
}

/*
 * @brief  ADC1 IP notification stub - no processing in polling mode.
 */
void Adc_Ipw_Adc1EndConversionNotification(uint8 ControlChanIdx)
{
    (void)ControlChanIdx;
}

/*
 * @brief  ADC1 IRQ vector stub - routes to MCAL handler to clear pending flag.
 */
void ADC1_IRQHandler(void)
{
    Adc_Ipw_Adc0EndConversionNotification(0U);
}
