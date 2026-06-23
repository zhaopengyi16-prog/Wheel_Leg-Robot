/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : BSP_fdcan.c
  * @brief          : FDCAN 通信收发与原始帧缓存
  ******************************************************************************
  * @attention
  *
  * BSP 层只负责 FDCAN 硬件过滤、收发和原始 64 字节帧缓存，不直接修改 APP
  * 命令数据，也不下发执行器。目标地址、命令字和 CRC 的业务判断由 APP 层完成。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "BSP_fdcan.h"
#include "APP_BoardConfig.h"
#include "APP_CanProtocol.h"
#include "fdcan.h"
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define BSP_FDCAN_TARGET_ID_MASK ((uint32_t)(0xFFUL << APP_CAN_SHIFT_TARGET_ID))

/* Private variables ---------------------------------------------------------*/
static BSP_FDCAN_RxFrame_t g_fdcan_rx_frame;
static volatile uint8_t g_fdcan_rx_frame_ready;
static volatile uint32_t g_fdcan_rx_overwrite_count;

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  FDCAN 用户初始化函数
  * @note   配置本板节点 ID 与广播 ID 扩展帧过滤器，随后启动 FDCAN 和 RX 中断。
  */
void User_FDCAN_Init(void)
{
    FDCAN_FilterTypeDef sFilterConfig;
    const APP_BoardConfig_t *board_config = APP_BoardConfig_Get();

    /* 1. 本板目标 ID 过滤器：只接收发给当前节点的扩展数据帧。 */
    sFilterConfig.IdType = FDCAN_EXTENDED_ID;
    sFilterConfig.FilterIndex = 0U;
    sFilterConfig.FilterType = FDCAN_FILTER_MASK;
    sFilterConfig.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
    sFilterConfig.FilterID1 = ((uint32_t)board_config->node_id << APP_CAN_SHIFT_TARGET_ID);
    sFilterConfig.FilterID2 = BSP_FDCAN_TARGET_ID_MASK;

    if (HAL_FDCAN_ConfigFilter(&hfdcan1, &sFilterConfig) != HAL_OK)
    {
        Error_Handler();
    }

    /* 2. 广播目标 ID 过滤器：用于急停、同步查询等全局命令。 */
    sFilterConfig.FilterIndex = 1U;
    sFilterConfig.FilterID1 = ((uint32_t)APP_CAN_NODE_ID_BROADCAST << APP_CAN_SHIFT_TARGET_ID);
    sFilterConfig.FilterID2 = BSP_FDCAN_TARGET_ID_MASK;

    if (HAL_FDCAN_ConfigFilter(&hfdcan1, &sFilterConfig) != HAL_OK)
    {
        Error_Handler();
    }

    /* 3. 未匹配过滤器的帧全部拒收，远程帧也拒收。 */
    HAL_FDCAN_ConfigGlobalFilter(&hfdcan1,
                                 FDCAN_REJECT,
                                 FDCAN_REJECT,
                                 FDCAN_FILTER_REMOTE,
                                 FDCAN_FILTER_REMOTE);

    /* 4. 启动 FDCAN 模块，正式接入总线。 */
    if (HAL_FDCAN_Start(&hfdcan1) != HAL_OK)
    {
        Error_Handler();
    }

    /* 5. 激活 RX FIFO0 新消息中断。 */
    if (HAL_FDCAN_ActivateNotification(&hfdcan1,
                                       FDCAN_IT_RX_FIFO0_NEW_MESSAGE,
                                       0) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
  * @brief  FDCAN 通用数据包发送函数
  * @param  Priority 优先级，例如 APP_CAN_PRIORITY_REALTIME
  * @param  Cmd_Word 命令字，例如 APP_CAN_CMD_HARDWARE_ALARM
  * @param  Target_ID 目标节点 ID
  * @param  pPayload 指向 64 字节上行负载结构体的指针
  * @retval HAL_StatusTypeDef
  */
HAL_StatusTypeDef BSP_FDCAN_Send_Packet(uint32_t Priority,
                                        uint32_t Cmd_Word,
                                        uint32_t Target_ID,
                                        FDCAN_Data_TX_Buf_t *pPayload)
{
    FDCAN_TxHeaderTypeDef TxHeader;
    const APP_BoardConfig_t *board_config = APP_BoardConfig_Get();
    uint32_t ext_id;

    if (pPayload == 0)
    {
        return HAL_ERROR;
    }

    /* 动态组装 29-bit 扩展 ID。 */
    ext_id = ((Priority << APP_CAN_SHIFT_PRIORITY) |
              (Cmd_Word << APP_CAN_SHIFT_COMMAND) |
              (Target_ID << APP_CAN_SHIFT_TARGET_ID) |
              ((uint32_t)board_config->node_id << APP_CAN_SHIFT_SOURCE_ID));

    TxHeader.Identifier = ext_id;
    TxHeader.IdType = FDCAN_EXTENDED_ID;
    TxHeader.TxFrameType = FDCAN_DATA_FRAME;
    TxHeader.DataLength = FDCAN_DLC_BYTES_64;
    TxHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    TxHeader.BitRateSwitch = FDCAN_BRS_ON;
    TxHeader.FDFormat = FDCAN_FD_CAN;
    TxHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    TxHeader.MessageMarker = 0U;

    return HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1,
                                         &TxHeader,
                                         (uint8_t *)pPayload);
}

/**
  * @brief  从 BSP 原始接收缓存中取出一帧
  * @param  frame 输出帧缓存指针
  * @retval 1 表示取到新帧，0 表示当前没有新帧或参数无效
  * @note   该接口清除 ready 标志；业务校验、目标判断和命令提交由 APP 层完成。
  */
uint8_t BSP_FDCAN_TryReadRxFrame(BSP_FDCAN_RxFrame_t *frame)
{
    uint8_t has_frame = 0U;

    if (frame == 0)
    {
        return 0U;
    }

    __disable_irq();
    if (g_fdcan_rx_frame_ready != 0U)
    {
        memcpy(frame, &g_fdcan_rx_frame, sizeof(BSP_FDCAN_RxFrame_t));
        g_fdcan_rx_frame_ready = 0U;
        has_frame = 1U;
    }
    __enable_irq();

    return has_frame;
}

/**
  * @brief  FDCAN 接收 FIFO0 中断回调函数
  * @param  hfdcan FDCAN 句柄
  * @param  RxFifo0ITs FIFO0 中断标志
  * @note   中断中只搬运 64 字节原始帧，不执行协议业务和执行器控制。
  */
void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs)
{
    FDCAN_RxHeaderTypeDef RxHeader;
    uint8_t RxData[64];

    if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) != RESET)
    {
        if (HAL_FDCAN_GetRxMessage(hfdcan,
                                   FDCAN_RX_FIFO0,
                                   &RxHeader,
                                   RxData) == HAL_OK)
        {
            if ((RxHeader.IdType == FDCAN_EXTENDED_ID) &&
                (RxHeader.RxFrameType == FDCAN_DATA_FRAME) &&
                (RxHeader.DataLength == FDCAN_DLC_BYTES_64))
            {
                /* 如果 APP 尚未取走上一帧，这里记录覆盖次数，后续可用于诊断。 */
                if (g_fdcan_rx_frame_ready != 0U)
                {
                    g_fdcan_rx_overwrite_count++;
                }

                g_fdcan_rx_frame.identifier = RxHeader.Identifier;
                g_fdcan_rx_frame.data_length = RxHeader.DataLength;
                memcpy(g_fdcan_rx_frame.data, RxData, sizeof(g_fdcan_rx_frame.data));
                g_fdcan_rx_frame_ready = 1U;
            }
        }

        HAL_FDCAN_ActivateNotification(hfdcan,
                                       FDCAN_IT_RX_FIFO0_NEW_MESSAGE,
                                       0);
    }
}
