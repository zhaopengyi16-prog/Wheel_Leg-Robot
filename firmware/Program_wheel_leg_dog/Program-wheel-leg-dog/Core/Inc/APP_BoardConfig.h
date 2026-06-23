/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : APP_BoardConfig.h
  * @brief          : 前后驱动板编译期配置接口
  ******************************************************************************
  * @attention
  *
  * 前后驱动板硬件完全相同，后板采用镜像安装。板角色、节点 ID、舵机 ID、
  * 电机通道和方向修正统一由本模块提供，APP 业务代码不再散落板级判断。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __APP_BOARD_CONFIG_H__
#define __APP_BOARD_CONFIG_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

/* Exported constants --------------------------------------------------------*/
/** @defgroup APP_Board_Role 板角色编译宏
  * @brief 使用 APP_BOARD_ROLE 选择前板或后板构建
  * @{
  */
#define APP_BOARD_ROLE_FRONT 1U /*!< 前驱动板：节点 0x01 */
#define APP_BOARD_ROLE_REAR  2U /*!< 后驱动板：节点 0x02 */

#ifndef APP_BOARD_ROLE
#define APP_BOARD_ROLE APP_BOARD_ROLE_FRONT /*!< 未指定时保持前板默认行为 */
#endif

#if ((APP_BOARD_ROLE != APP_BOARD_ROLE_FRONT) && \
     (APP_BOARD_ROLE != APP_BOARD_ROLE_REAR))
#error "APP_BOARD_ROLE must be APP_BOARD_ROLE_FRONT or APP_BOARD_ROLE_REAR"
#endif
/**
  * @}
  */

/* Exported types ------------------------------------------------------------*/
/**
  * @brief APP 电机槽位对应的底层 BLDC 通道
  */
typedef enum
{
    APP_MOTOR_CHANNEL_A = 0, /*!< TIM1 对应的 BLDC A 通道 */
    APP_MOTOR_CHANNEL_B = 1  /*!< TIM8 对应的 BLDC B 通道 */
} APP_MotorChannel_t;

/**
  * @brief 单块驱动板的只读配置
  * @note  direction_inverted 为 1 时，把车辆级方向反转为 BSP 原始方向。
  */
typedef struct
{
    uint8_t role;                       /*!< APP_BOARD_ROLE_FRONT/REAR */
    uint8_t node_id;                    /*!< FDCAN 本机节点 ID */
    uint8_t servo1_id;                  /*!< 下行 Servo1 槽位对应的实物 ID */
    uint8_t servo2_id;                  /*!< 下行 Servo2 槽位对应的实物 ID */
    APP_MotorChannel_t motor1_channel;  /*!< 下行 Motor1 对应的 BSP 通道 */
    APP_MotorChannel_t motor2_channel;  /*!< 下行 Motor2 对应的 BSP 通道 */
    uint8_t motor1_direction_inverted;  /*!< Motor1 镜像方向修正 */
    uint8_t motor2_direction_inverted;  /*!< Motor2 镜像方向修正 */
} APP_BoardConfig_t;

/* Exported functions prototypes --------------------------------------------*/
/**
  * @brief  获取当前编译目标的板级配置
  * @retval 指向只读 APP_BoardConfig_t 的指针
  * @note   返回对象为静态常量，调用者不得修改或释放。
  */
const APP_BoardConfig_t *APP_BoardConfig_Get(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_BOARD_CONFIG_H__ */
