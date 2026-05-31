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
*                          Polling mode, direct register read
*
*   Hardware mapping:
*     DRIVER    → AdcGroup_FSR402      / ADC1 SE8 / PTB13
*     PASSENGER → AdcGroup_FSR402_Pass / ADC1 SE7 / PTB12
*==================================================================================================*/

#ifndef CDD_FSR402_H
#define CDD_FSR402_H

#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
*                                        INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"

/*==================================================================================================
*                              SOURCE FILE VERSION INFORMATION
==================================================================================================*/
#define CDD_FSR402_VENDOR_ID                    (43U)
#define CDD_FSR402_MODULE_ID                    (255U)
#define CDD_FSR402_AR_RELEASE_MAJOR_VERSION     (4U)
#define CDD_FSR402_AR_RELEASE_MINOR_VERSION     (7U)
#define CDD_FSR402_AR_RELEASE_REVISION_VERSION  (0U)
#define CDD_FSR402_SW_MAJOR_VERSION             (2U)
#define CDD_FSR402_SW_MINOR_VERSION             (1U)
#define CDD_FSR402_SW_PATCH_VERSION             (0U)

/*==================================================================================================
*                                          CONSTANTS
==================================================================================================*/
/** @brief ADC 12-bit resolution — maximum raw value */
#define CDD_FSR402_ADC_MAX_RAW                  (4095U)

/** @brief Default threshold to detect seat occupancy */
#define CDD_FSR402_OCCUPIED_THRESHOLD           (800U)

/** @brief Timeout for COCO bit polling (number of loop iterations) */
#define CDD_FSR402_CONV_TIMEOUT                 (200000U)

/*==================================================================================================
*                                      TYPE DEFINITIONS
==================================================================================================*/
/**
 * @brief   Return status type for CDD_FSR402 API functions.
 */
typedef enum
{
    CDD_FSR402_OK       = 0x00U,  /**< Operation successful              */
    CDD_FSR402_NOT_INIT = 0x01U,  /**< Driver not initialized            */
    CDD_FSR402_TIMEOUT  = 0x02U,  /**< Conversion timeout (COCO not set) */
    CDD_FSR402_ERROR    = 0x03U   /**< Invalid parameter or read error   */
} CDD_FSR402_StatusType;

/**
 * @brief   Sensor identifier — selects which FSR402 to read.
 */
typedef enum
{
    CDD_FSR402_SENSOR_DRIVER    = 0U,  /**< Driver seat    — ADC1 SE8 / PTB13 */
    CDD_FSR402_SENSOR_PASSENGER = 1U   /**< Passenger seat — ADC1 SE7 / PTB12 */
} CDD_FSR402_SensorId;

/*==================================================================================================
*                                    FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief   Initialize the FSR402 CDD.
 * @details Sets software trigger mode on ADC1. Must be called after Adc_Init().
 * @pre     Adc_Init() has been called.
 */
void CDD_FSR402_Init(void);

/**
 * @brief   De-initialize the FSR402 CDD.
 * @details Calls Adc_DeInit() and resets internal state.
 */
void CDD_FSR402_DeInit(void);

/**
 * @brief   Read raw ADC value from a specific FSR402 sensor.
 * @details Triggers a software conversion on ADC1 and reads the result
 *          register directly (polling COCO bit).
 *
 * @param[in]  sensorId   Sensor to read: DRIVER or PASSENGER
 * @param[out] pRawValue  Pointer to store the 12-bit result (0–4095)
 *                          0    → no force applied (seat empty)
 *                          4095 → maximum force (seat occupied)
 * @return  CDD_FSR402_OK      on success
 * @return  CDD_FSR402_NOT_INIT if Init() was not called
 * @return  CDD_FSR402_ERROR   if parameter is invalid
 */
CDD_FSR402_StatusType CDD_FSR402_GetRaw(CDD_FSR402_SensorId  sensorId,
                                         uint16              *pRawValue);

/**
 * @brief   Check whether a seat is occupied based on ADC threshold.
 * @details Internally calls CDD_FSR402_GetRaw(). Returns FALSE on read error.
 *
 * @param[in] sensorId   Sensor to check: DRIVER or PASSENGER
 * @param[in] threshold  ADC threshold value (recommended: CDD_FSR402_OCCUPIED_THRESHOLD)
 * @return  TRUE  if raw ADC value exceeds threshold (seat occupied)
 * @return  FALSE otherwise or on error
 */
boolean CDD_FSR402_IsOccupied(CDD_FSR402_SensorId sensorId, uint16 threshold);

/*==================================================================================================
*                              IRQ / NOTIFICATION STUBS
*   Required by Adc_Ip_PBcfg.c (ConversionCompleteNotification) and
*   IntCtrl_Ip_Cfg.c (vector table). Driver operates in polling mode;
*   these functions do not perform any real processing.
==================================================================================================*/

/** @brief Stub — routes ADC1 IP notification to MCAL logical unit 0 handler. */
void Adc_Ipw_Adc1EndConversionNotification(uint8 ControlChanIdx);

/** @brief Stub — ADC1 IRQ vector; routes to MCAL internal handler. */
void ADC1_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* CDD_FSR402_H */
