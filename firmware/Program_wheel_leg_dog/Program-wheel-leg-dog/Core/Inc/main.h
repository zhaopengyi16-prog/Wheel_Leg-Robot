/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define A_SLEEP_Pin GPIO_PIN_3
#define A_SLEEP_GPIO_Port GPIOA
#define B_SLEEP_Pin GPIO_PIN_4
#define B_SLEEP_GPIO_Port GPIOA
#define B_motor_U_Pin GPIO_PIN_7
#define B_motor_U_GPIO_Port GPIOA
#define Encoder_IIC_B_SCL_Pin GPIO_PIN_4
#define Encoder_IIC_B_SCL_GPIO_Port GPIOC
#define Encoder_IIC_B_SDA_Pin GPIO_PIN_5
#define Encoder_IIC_B_SDA_GPIO_Port GPIOC
#define B_motor_V_Pin GPIO_PIN_0
#define B_motor_V_GPIO_Port GPIOB
#define B_motor_W_Pin GPIO_PIN_1
#define B_motor_W_GPIO_Port GPIOB
#define MCU_TIM1_BKIN_IN_Pin GPIO_PIN_12
#define MCU_TIM1_BKIN_IN_GPIO_Port GPIOB
#define A_motor_U_Pin GPIO_PIN_13
#define A_motor_U_GPIO_Port GPIOB
#define A_motor_V_Pin GPIO_PIN_14
#define A_motor_V_GPIO_Port GPIOB
#define A_motor_W_Pin GPIO_PIN_15
#define A_motor_W_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
