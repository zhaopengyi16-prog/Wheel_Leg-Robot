/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : BSP_fdcan.h
  * @brief          : Canfd communication agreement
  ******************************************************************************
  * @attention
  *
  *
  *
  *
  ******************************************************************************
  */
#ifndef __BSP_FDCAN_H__    
#define __BSP_FDCAN_H__    

#ifdef __cplusplus
extern "C" {
#endif


/* ========================================= */

#include "main.h"
#include "BSP_Robot_types.h"


/* Exported types ------------------------------------------------------------*/
/**
  * @brief FDCAN BSP 层原始接收帧缓存
  * @note  该结构只保存硬件帧头和 64 字节负载，不承载业务解析结果。
  */
typedef struct
{
    uint32_t identifier;   /*!< 29-bit 扩展帧 ID */
    uint32_t data_length;  /*!< HAL FDCAN DLC 编码，例如 FDCAN_DLC_BYTES_64 */
    uint8_t data[64];      /*!< 原始 64 字节负载 */
} BSP_FDCAN_RxFrame_t;



HAL_StatusTypeDef BSP_FDCAN_Send_Packet(uint32_t Priority, uint32_t Cmd_Word, uint32_t Target_ID, FDCAN_Data_TX_Buf_t *pPayload);
uint8_t BSP_FDCAN_TryReadRxFrame(BSP_FDCAN_RxFrame_t *frame);

extern void User_FDCAN_Init(void);

/* ========================================= */

#ifdef __cplusplus
}
#endif

#endif 

