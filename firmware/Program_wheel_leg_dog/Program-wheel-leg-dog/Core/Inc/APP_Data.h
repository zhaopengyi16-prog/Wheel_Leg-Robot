/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : APP_Data.h
  * @brief          : 板级应用数据与主循环任务接口
  ******************************************************************************
  * @attention
  *
  * 本模块只保留正式业务入口，不包含舞蹈、跳跃、轮子识别或其他阻塞测试序列。
  * 当前 CAN 接收缓存、状态机、通信超时和反馈组包将在后续阶段继续完善。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __APP_DATA_H__
#define __APP_DATA_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "BSP_Robot_types.h"

/* Exported variables --------------------------------------------------------*/
extern FDCAN_Data_RX_Buf_t g_Latest_RX_Data; /*!< 最新下行控制帧，当前由 APP CAN 任务提交 */
extern FDCAN_Data_TX_Buf_t g_Latest_TX_Data; /*!< 最新上行状态帧，组包逻辑待完善 */

/* Exported functions prototypes --------------------------------------------*/
/**
  * @brief 初始化板级应用数据
  * @note  清空上下行数据，并把两个 BLDC 命令槽初始化为停止状态。
  */
void APP_Board_Data_Init(void);

/**
  * @brief 从 BSP FDCAN 原始帧缓存中处理一帧，并在合法时提交为新执行命令
  * @note  当前只提交 APP_CAN_CMD_ACTION_EXECUTE；APP_CAN_CMD_STATUS_QUERY 预留给后续反馈任务。
  */
void APP_CAN_ProcessRx_Task(void);

/**
  * @brief 将当前下行帧中的两个电机命令应用到板级 BLDC 通道
  * @note  Motor1/2 通道和方向修正由 APP_BoardConfig 提供。
  */
void APP_Board_ApplyMotorCommand(void);

/**
  * @brief 当前主循环调用的板级命令任务
  * @note  只有 APP CAN 任务提交新执行命令后，才会应用 BLDC 并下发舵机命令。
  */
void Board_Main_Cmd_Task(void);

/**
  * @brief 板级反馈数据整理入口
  * @note  上行状态组包逻辑将在 CAN 协议和 APP 状态机阶段完善。
  */
void Board_Data_Recall_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_DATA_H__ */
