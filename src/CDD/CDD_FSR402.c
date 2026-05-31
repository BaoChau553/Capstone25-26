/*==================================================================================================
*   Project              : Capstone — Airbag ECU
*   Platform             : CORTEXM
*   Peripheral           : ADC1
*   Dependencies         : Adc, Port
*
*   Autosar Version      : 4.7.0
*   SW Version           : 2.1.0
*
*   Description          : Complex Device Driver — FSR402 Force Sensor
*                          Polling mode, direct ADC1 register access
*
*   Hardware mapping:
*     DRIVER    → AdcGroup_FSR402      / ADC1 SE8 / PTB13 / PCR 45
*     PASSENGER → AdcGroup_FSR402_Pass / ADC1 SE7 / PTB12 / PCR 44
*==================================================================================================*/

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        INCLUDE FILES
==================================================================================================*/
#include "CDD_FSR402.h"
#include "Adc.h"
#include "Adc_Cfg.h"
#include "Adc_CfgDefines.h"
#include "S32K144_ADC.h"

/*==================================================================================================
*                              SOURCE FILE VERSION INFORMATION
==================================================================================================*/
#define CDD_FSR402_VENDOR_ID_C                    (43U)
#define CDD_FSR402_AR_RELEASE_MAJOR_VERSION_C     (4U)
#define CDD_FSR402_AR_RELEASE_MINOR_VERSION_C     (7U)
#define CDD_FSR402_AR_RELEASE_REVISION_VERSION_C  (0U)
#define CDD_FSR402_SW_MAJOR_VERSION_C             (2U)
#define CDD_FSR402_SW_MINOR_VERSION_C             (1U)
#define CDD_FSR402_SW_PATCH_VERSION_C             (0U)

/*==================================================================================================
*                                     FILE VERSION CHECKS
==================================================================================================*/
#if (CDD_FSR402_VENDOR_ID_C != CDD_FSR402_VENDOR_ID)
    #error "CDD_FSR402.c and CDD_FSR402.h have different vendor IDs"
#endif
#if ((CDD_FSR402_SW_MAJOR_VERSION_C != CDD_FSR402_SW_MAJOR_VERSION) || \
     (CDD_FSR402_SW_MINOR_VERSION_C != CDD_FSR402_SW_MINOR_VERSION) || \
     (CDD_FSR402_SW_PATCH_VERSION_C != CDD_FSR402_SW_PATCH_VERSION))
    #error "Software version mismatch between CDD_FSR402.c and CDD_FSR402.h"
#endif

/*==================================================================================================
*                                      LOCAL CONSTANTS
==================================================================================================*/
/** @brief ADC1 SC1 channel select — SE8 (PTB13, Driver) */
#define CDD_FSR402_ADC_CHAN_SE8         (8U)

/** @brief ADC1 SC1 channel select — SE7 (PTB12, Passenger) */
#define CDD_FSR402_ADC_CHAN_SE7         (7U)

/** @brief Mask for ADCH bits in SC1 register */
#define CDD_FSR402_SC1_ADCH_MASK        (0x1FU)

/** @brief COCO (Conversion Complete) bit mask in SC1 register */
#define CDD_FSR402_SC1_COCO_MASK        (0x80U)

/** @brief ADTRG bit mask in SC2 register (0 = software trigger) */
#define CDD_FSR402_SC2_ADTRG_MASK       (0x40U)

/** @brief Mask to extract 12-bit result from R register */
#define CDD_FSR402_RESULT_12BIT_MASK    (0x0FFFU)

/*==================================================================================================
*                                      LOCAL VARIABLES
==================================================================================================*/
/** @brief Initialization state flag */
static boolean s_FSR402_Initialized = FALSE;

/** @brief Map from CDD_FSR402_SensorId to AUTOSAR ADC group ID */
static const Adc_GroupType s_GroupMap[2U] =
{
    AdcConf_AdcGroup_AdcGroup_FSR402,       /* [0] DRIVER    — SE8 / PTB13 */
    AdcConf_AdcGroup_AdcGroup_FSR402_Pass   /* [1] PASSENGER — SE7 / PTB12 */
};

/*==================================================================================================
*                              IRQ / NOTIFICATION STUBS
==================================================================================================*/
extern void Adc_Ipw_Adc0EndConversionNotification(uint8 ControlChanIdx);

/**
 * @brief   Routes ADC1 IP-level notification to MCAL logical unit 0 handler.
 * @details Required by Adc_Ip_PBcfg.c ConversionCompleteNotification pointer.
 *          No processing performed — driver operates in polling mode.
 */
void Adc_Ipw_Adc1EndConversionNotification(uint8 ControlChanIdx)
{
    (void)ControlChanIdx;
}

/**
 * @brief   ADC1 IRQ vector handler.
 * @details Required by IntCtrl_Ip_Cfg.c vector table entry.
 *          Routes to MCAL internal handler to clear pending interrupt flag.
 */
void ADC1_IRQHandler(void)
{
    Adc_Ipw_Adc0EndConversionNotification(0U);
}

/*==================================================================================================
*                                    LOCAL FUNCTIONS
==================================================================================================*/
/**
 * @brief   Trigger a software conversion on ADC1 and read the result register.
 * @details Writes the channel selection to SC1[0], polls the COCO bit,
 *          then reads R[0]. Bypasses MCAL to avoid dependency on IRQ.
 *
 * @param[in]  channel  ADC input channel number (SE7 or SE8)
 * @return     12-bit ADC result (0–4095), or 0 on timeout
 */
static uint16 CDD_FSR402_ReadRegister(uint8 channel)
{
    uint32 u32Timeout = CDD_FSR402_CONV_TIMEOUT;

    /* Write channel to SC1A — triggers software conversion
     * AIEN = 0 (no interrupt), DIFF = 0 (single-ended) */
    IP_ADC1->SC1[0U] = (uint32)(channel & CDD_FSR402_SC1_ADCH_MASK);

    /* Poll COCO bit until conversion complete or timeout */
    while (((IP_ADC1->SC1[0U] & CDD_FSR402_SC1_COCO_MASK) == 0U)
           && (u32Timeout > 0U))
    {
        u32Timeout--;
    }

    /* Return result — 0 on timeout */
    return (uint16)(IP_ADC1->R[0U] & CDD_FSR402_RESULT_12BIT_MASK);
}

/*==================================================================================================
*                                    GLOBAL FUNCTIONS
==================================================================================================*/

/*================================================================================================*/
/**
 * @brief   Initialize the FSR402 CDD.
 * @details Sets ADC1 to software trigger mode and marks driver as initialized.
 *          Must be called after Adc_Init() in main().
 */
/*================================================================================================*/
void CDD_FSR402_Init(void)
{
    /* Ensure ADC1 uses software trigger (ADTRG = 0) */
    IP_ADC1->SC2 = (IP_ADC1->SC2 & ~CDD_FSR402_SC2_ADTRG_MASK);

    s_FSR402_Initialized = TRUE;
}

/*================================================================================================*/
/**
 * @brief   De-initialize the FSR402 CDD.
 */
/*================================================================================================*/
void CDD_FSR402_DeInit(void)
{
    Adc_DeInit();
    s_FSR402_Initialized = FALSE;
}

/*================================================================================================*/
/**
 * @brief   Read raw ADC value from a specific FSR402 sensor.
 */
/*================================================================================================*/
CDD_FSR402_StatusType CDD_FSR402_GetRaw(CDD_FSR402_SensorId  sensorId,
                                          uint16              *pRawValue)
{
    uint8 u8Channel;

    /* Validate preconditions */
    if (s_FSR402_Initialized == FALSE)
    {
        return CDD_FSR402_NOT_INIT;
    }
    if (pRawValue == NULL_PTR)
    {
        return CDD_FSR402_ERROR;
    }
    if ((uint8)sensorId > (uint8)CDD_FSR402_SENSOR_PASSENGER)
    {
        return CDD_FSR402_ERROR;
    }

    /* Select ADC channel based on sensor */
    if (sensorId == CDD_FSR402_SENSOR_DRIVER)
    {
        u8Channel = CDD_FSR402_ADC_CHAN_SE8;   /* PTB13 — Driver seat */
    }
    else
    {
        u8Channel = CDD_FSR402_ADC_CHAN_SE7;   /* PTB12 — Passenger seat */
    }

    /* Trigger conversion and read result from hardware register */
    *pRawValue = CDD_FSR402_ReadRegister(u8Channel);

    return CDD_FSR402_OK;
}

/*================================================================================================*/
/**
 * @brief   Check whether a seat is occupied based on ADC threshold.
 */
/*================================================================================================*/
boolean CDD_FSR402_IsOccupied(CDD_FSR402_SensorId sensorId, uint16 threshold)
{
    uint16 u16Raw = 0U;

    if (CDD_FSR402_GetRaw(sensorId, &u16Raw) != CDD_FSR402_OK)
    {
        return FALSE;
    }

    return (boolean)(u16Raw > threshold);
}

#ifdef __cplusplus
}
#endif
