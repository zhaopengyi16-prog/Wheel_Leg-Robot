/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : APP_BoardConfig.c
  * @brief          : 前后驱动板编译期配置实现
  ******************************************************************************
  * @attention
  *
  * 当前 Keil Target 显式定义 APP_BOARD_ROLE=1，默认生成前板固件；
  * 后板构建使用 APP_BOARD_ROLE=2。板级映射依据 BOARD_MAPPING_CONFIRMATION.md。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "APP_BoardConfig.h"
#include "APP_CanProtocol.h"

/* Private variables ---------------------------------------------------------*/
#if (APP_BOARD_ROLE == APP_BOARD_ROLE_REAR)

/**
  * @brief 后板配置：A=右后，B=左后，车辆方向相对 BSP 原始方向反转
  */
static const APP_BoardConfig_t g_board_config =
{
    APP_BOARD_ROLE_REAR,
    APP_CAN_NODE_ID_REAR_DRIVE,
    3U,
    4U,
    APP_MOTOR_CHANNEL_A,
    APP_MOTOR_CHANNEL_B,
    1U,
    1U
};

#else

/**
  * @brief 前板配置：A=左前，B=右前，车辆方向与 BSP 原始方向一致
  */
static const APP_BoardConfig_t g_board_config =
{
    APP_BOARD_ROLE_FRONT,
    APP_CAN_NODE_ID_FRONT_DRIVE,
    1U,
    2U,
    APP_MOTOR_CHANNEL_A,
    APP_MOTOR_CHANNEL_B,
    0U,
    0U
};

#endif

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  获取当前编译目标的板级配置
  * @retval 指向只读 APP_BoardConfig_t 的指针
  */
const APP_BoardConfig_t *APP_BoardConfig_Get(void)
{
    return &g_board_config;
}
