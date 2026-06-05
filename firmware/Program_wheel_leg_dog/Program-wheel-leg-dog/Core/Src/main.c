/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "fdcan.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "BSP_fdcan.h"
#include "BSP_servo.h"
#include "BSP_foc_openloop.h"
#include "BSP_5600iic.h"
#include "BSP_bldc_6step.h"
#include "APP_Data.h"
#include "APP_Dance.h"
#include "APP_Jump.h"
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

// 定义联合体，利用内存共享快速转换 float 到 byte 数组
typedef union {
    float fdata[4];       // 存放 4 个浮点数 (共 16 字节)
    uint8_t bytes[20];    // 16字节数据 + 4字节协议帧尾 = 20 字节
} Vofa_Data_t;

Vofa_Data_t vofa_tx;

/**
 * @brief 串口发送函数 采用vofo+协议进行发送
 * @note  请在 main 的 while(1) 中调用，切勿放入定时器中断！
 */
void Verify_Text_VOFA(void)
{
  

    vofa_tx.fdata[0] = 0; 
     vofa_tx.fdata[1] = motor1.DutyA;
    vofa_tx.fdata[2] = motor1.DutyB; 
    vofa_tx.fdata[3] = motor1.DutyC;     
    // 塞入 VOFA+ 的 JustFloat 协议帧尾
    vofa_tx.bytes[16] = 0x00;
    vofa_tx.bytes[17] = 0x00;
    vofa_tx.bytes[18] = 0x80;
    vofa_tx.bytes[19] = 0x7F;

    // 半双工串口发送
    //HAL_HalfDuplex_EnableTransmitter(&huart1);
    HAL_UART_Transmit(&huart1, vofa_tx.bytes, 20, 10); 
    //HAL_HalfDuplex_EnableReceiver(&huart1);
}

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
 
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_FDCAN1_Init();
  MX_USART1_UART_Init();
  MX_TIM1_Init();
  MX_ADC1_Init();
  MX_TIM8_Init();
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  /*!<Hardware Init*/
  User_FDCAN_Init();
  BSP_Servo_Start_DMA_Rx_Init();
  BSP_BLDC_6Step_Init();
  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  /*!<Data Init*/
  //Front_Board_Data_Init();
  //Back_Board_Data_Init();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // 前驱双电机开环测试：前进、后退、差速转向，循环执行。
    // A/B 对应实际左右轮方向仍需按实车接线确认；若转向相反，交换 A/B 方向即可。
    static uint8_t front_drive_test_step = 0U;
    static uint8_t front_drive_last_step = 0xFFU;
    static uint32_t front_drive_step_tick = 0U;
    uint32_t now_tick = HAL_GetTick();

    if (front_drive_last_step != front_drive_test_step)
    {
      front_drive_last_step = front_drive_test_step;
      front_drive_step_tick = now_tick;

      switch (front_drive_test_step)
      {
        case 0U: // 前进 3s
          BSP_BLDC_6Step_SetMotorA(2500U, 5U, BLDC_DIR_FORWARD);
          BSP_BLDC_6Step_SetMotorB(2500U, 5U, BLDC_DIR_FORWARD);
          break;

        case 1U: // 后退 3s
          BSP_BLDC_6Step_SetMotorA(2500U, 5U, BLDC_DIR_REVERSE);
          BSP_BLDC_6Step_SetMotorB(2500U, 5U, BLDC_DIR_REVERSE);
          break;

        case 2U: // 差速左转 3s
          BSP_BLDC_6Step_SetMotorA(2500U, 5U, BLDC_DIR_REVERSE);
          BSP_BLDC_6Step_SetMotorB(2500U, 5U, BLDC_DIR_FORWARD);
          break;

        case 3U: // 差速右转 3s
          BSP_BLDC_6Step_SetMotorA(2500U, 5U, BLDC_DIR_FORWARD);
          BSP_BLDC_6Step_SetMotorB(2500U, 5U, BLDC_DIR_REVERSE);
          break;

        default: // 停止 1s 后重新开始
          BSP_BLDC_6Step_StopMotorA();
          BSP_BLDC_6Step_StopMotorB();
          break;
      }
    }

    if (((front_drive_test_step < 4U) && ((now_tick - front_drive_step_tick) >= 3000U)) ||
        ((front_drive_test_step >= 4U) && ((now_tick - front_drive_step_tick) >= 1000U)))
    {
      front_drive_test_step++;
      if (front_drive_test_step > 4U)
      {
        front_drive_test_step = 0U;
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV4;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {

  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
