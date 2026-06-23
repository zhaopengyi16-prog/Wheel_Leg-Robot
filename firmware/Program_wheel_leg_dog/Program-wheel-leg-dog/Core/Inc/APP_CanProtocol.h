/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : APP_CanProtocol.h
  * @brief          : CAN FD 分布式通信协议字段定义
  ******************************************************************************
  * @attention
  *
  * 本文件只定义 29-bit 扩展帧 ID 布局、节点地址、命令字和优先级等协议常量。
  * 当前板角色和执行器映射由 APP_BoardConfig 提供；FDCAN 外设收发由 BSP_fdcan 提供。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __APP_CAN_PROTOCOL_H__
#define __APP_CAN_PROTOCOL_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

/* Exported constants --------------------------------------------------------*/
/** @defgroup APP_CAN_Node_IDs 节点设备地址分配
  * @{
  */
#define APP_CAN_NODE_ID_HOST        ((uint8_t)0x00U) /*!< 主控节点 */
#define APP_CAN_NODE_ID_FRONT_DRIVE ((uint8_t)0x01U) /*!< 前驱动板 */
#define APP_CAN_NODE_ID_REAR_DRIVE  ((uint8_t)0x02U) /*!< 后驱动板 */
#define APP_CAN_NODE_ID_BROADCAST   ((uint8_t)0xFFU) /*!< 全局广播地址 */
/**
  * @}
  */

/** @defgroup APP_CAN_Command_Words 核心命令字
  * @{
  */
#define APP_CAN_CMD_ACTION_EXECUTE ((uint32_t)0x00U) /*!< 动作执行指令，下行 */
#define APP_CAN_CMD_STATUS_QUERY   ((uint32_t)0x01U) /*!< 状态查询指令，下行 */
#define APP_CAN_CMD_REALTIME_FB    ((uint32_t)0x10U) /*!< 实时状态反馈，上行 */
#define APP_CAN_CMD_HARDWARE_ALARM ((uint32_t)0x11U) /*!< 硬件故障报警，上行 */
/**
  * @}
  */

/** @defgroup APP_CAN_Priority_Levels 优先级等级定义
  * @note 数值越小，仲裁优先级越高。
  * @{
  */
#define APP_CAN_PRIORITY_REALTIME  ((uint32_t)0x00U) /*!< 实时/紧急指令 */
#define APP_CAN_PRIORITY_CONTROL   ((uint32_t)0x01U) /*!< 常规控制指令 */
#define APP_CAN_PRIORITY_FEEDBACK  ((uint32_t)0x02U) /*!< 状态反馈数据 */
#define APP_CAN_PRIORITY_CONFIG    ((uint32_t)0x05U) /*!< 参数配置指令 */
#define APP_CAN_PRIORITY_HEARTBEAT ((uint32_t)0x07U) /*!< 心跳包 */
/**
  * @}
  */

/** @defgroup APP_CAN_ID_Shifts 29-bit 扩展帧 ID 字段偏移
  * @{
  */
#define APP_CAN_SHIFT_PRIORITY  ((uint32_t)26U) /*!< 优先级字段 [28:26] */
#define APP_CAN_SHIFT_COMMAND   ((uint32_t)21U) /*!< 命令字字段 [25:21] */
#define APP_CAN_SHIFT_TARGET_ID ((uint32_t)13U) /*!< 目标地址字段 [20:13] */
#define APP_CAN_SHIFT_SOURCE_ID ((uint32_t)5U)  /*!< 源地址字段 [12:5] */
/**
  * @}
  */

#ifdef __cplusplus
}
#endif

#endif /* __APP_CAN_PROTOCOL_H__ */
