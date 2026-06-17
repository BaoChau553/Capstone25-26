/*==================================================================================================
 * CDD_FSR402.h
 * Complex Device Driver - FSR402 Force Sensor (seat occupancy).
 *
 * Hardware mapping:
 *   DRIVER    - ADC1 SE8 / PTB13
 *   PASSENGER - ADC1 SE7 / PTB12
 *
 * Polling mode, direct ADC1 register access.
 *==================================================================================================*/
#ifndef _CDD_FSR402_H_
#define _CDD_FSR402_H_

#include "Std_Types.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Version information */
#define CDD_FSR402_VENDOR_ID                    (43U)
#define CDD_FSR402_MODULE_ID                    (255U)
#define CDD_FSR402_AR_RELEASE_MAJOR_VERSION     (4U)
#define CDD_FSR402_AR_RELEASE_MINOR_VERSION     (7U)
#define CDD_FSR402_AR_RELEASE_REVISION_VERSION  (0U)
#define CDD_FSR402_SW_MAJOR_VERSION             (2U)
#define CDD_FSR402_SW_MINOR_VERSION             (1U)
#define CDD_FSR402_SW_PATCH_VERSION             (0U)

/* ADC resolution and threshold */
#define CDD_FSR402_ADC_MAX_RAW                  (255U)
#define CDD_FSR402_OCCUPIED_THRESHOLD           (100U)
#define CDD_FSR402_CONV_TIMEOUT                 (200000U)

/* Return status */
typedef enum
{
    CDD_FSR402_OK       = 0x00U,
    CDD_FSR402_NOT_INIT = 0x01U,
    CDD_FSR402_TIMEOUT  = 0x02U,
    CDD_FSR402_ERROR    = 0x03U
} CDD_FSR402_StatusType;

/* Sensor identifier */
typedef enum
{
    CDD_FSR402_SENSOR_DRIVER    = 0U,
    CDD_FSR402_SENSOR_PASSENGER = 1U
} CDD_FSR402_SensorId;

/*******************************************************************************
 * API
 ******************************************************************************/

/*
 * @brief  Initialize FSR402 CDD. Set ADC1 to software trigger mode.
 * @pre    Adc_Init() has been called.
 */
void CDD_FSR402_Init(void);

/*
 * @brief  De-initialize FSR402 CDD.
 */
void CDD_FSR402_DeInit(void);

/*
 * @brief  Read raw ADC value from a specific FSR402 sensor.
 * @param  sensorId   Sensor to read (DRIVER or PASSENGER).
 * @param  pRawValue  Output pointer for ADC raw value. Must not be NULL.
 */
CDD_FSR402_StatusType CDD_FSR402_GetRaw(CDD_FSR402_SensorId sensorId,
                                         uint16 *pRawValue);

/*
 * @brief  Check whether a seat is occupied based on ADC threshold.
 */
boolean CDD_FSR402_IsOccupied(CDD_FSR402_SensorId sensorId, uint16 threshold);

/*
 * @brief  ADC1 IP-level notification stub. Required by Adc_Ip_PBcfg.c.
 *         Driver operates in polling mode; no real processing.
 */
void Adc_Ipw_Adc1EndConversionNotification(uint8 ControlChanIdx);

/*
 * @brief  ADC1 IRQ vector stub. Required by IntCtrl_Ip_Cfg.c.
 */
void ADC1_IRQHandler(void);

#endif /* _CDD_FSR402_H_ */
