/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    rtc.c
  * @brief   This file provides code for the configuration
  *          of the RTC instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "rtc.h"

/* USER CODE BEGIN 0 */
#include <stdio.h>
#include "../../Drivers/stm32f1_rtc/stm32f1_rtc.h"
#include "../../Drivers/stm32f1_rtc/timestamp.h"
/* USER CODE END 0 */

RTC_HandleTypeDef hrtc;

/* RTC init function */
void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.AsynchPrediv = RTC_AUTO_1_SECOND;
  hrtc.Init.OutPut = RTC_OUTPUTSOURCE_ALARM;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN Check_RTC_BKUP */
  rtc_Init();

  RTC_UNIT dtRTC = rtc_GetTime();

  int date, month, year, hours,  minutes, seconds;
  if (sscanf((const char*)completeDate, "%2d.%2d.%2d %2d:%2d:%2d",
		  &date, &month, &year,
		  &hours, &minutes ,&seconds) != 6)
  {
	  return; // malformed build timestamp: keep the current RTC value
  }
  RTC_UNIT dtBuild =  {year, month,date,hours, minutes, seconds};

  uint32_t tsBuild = TS_GetSeconds(
		  dtBuild.year,
		  dtBuild.month,
		  dtBuild.date,
		  dtBuild.hours,
		  dtBuild.minutes,
		  dtBuild.seconds);

  uint32_t tsRTC = TS_GetSeconds(
		  dtRTC.year,
		  dtRTC.month,
		  dtRTC.date,
		  dtRTC.hours,
		  dtRTC.minutes,
		  dtRTC.seconds);

  // The build timestamp is captured before flashing, so allow a small
  // correction for the time spent programming the MCU.
  const uint32_t BUILD_TIME_CORRECTION_SECONDS = 12;
  tsBuild += BUILD_TIME_CORRECTION_SECONDS;
  TS_GetDateTime(tsBuild,
		  &dtBuild.year,
		  &dtBuild.month,
		  &dtBuild.date,
		  &dtBuild.hours,
		  &dtBuild.minutes,
		  &dtBuild.seconds);

  if (tsBuild > tsRTC)
  {
	  rtc_SetTime(dtBuild);
  }

  /* USER CODE END Check_RTC_BKUP */
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

void HAL_RTC_MspInit(RTC_HandleTypeDef* rtcHandle)
{

  if(rtcHandle->Instance==RTC)
  {
  /* USER CODE BEGIN RTC_MspInit 0 */

  /* USER CODE END RTC_MspInit 0 */
    HAL_PWR_EnableBkUpAccess();
    /* Enable BKP CLK enable for backup registers */
    __HAL_RCC_BKP_CLK_ENABLE();
    /* RTC clock enable */
    __HAL_RCC_RTC_ENABLE();
  /* USER CODE BEGIN RTC_MspInit 1 */

  /* USER CODE END RTC_MspInit 1 */
  }
}

void HAL_RTC_MspDeInit(RTC_HandleTypeDef* rtcHandle)
{

  if(rtcHandle->Instance==RTC)
  {
  /* USER CODE BEGIN RTC_MspDeInit 0 */

  /* USER CODE END RTC_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_RTC_DISABLE();
  /* USER CODE BEGIN RTC_MspDeInit 1 */

  /* USER CODE END RTC_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
