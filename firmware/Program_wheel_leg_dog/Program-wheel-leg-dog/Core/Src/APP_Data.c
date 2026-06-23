/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : APP_Data.c
  * @brief          : 板级应用数据、CAN 命令提交与执行器命令分发
  ******************************************************************************
  * @attention
  *
  * CAN 下行方向字段使用车辆级语义。前后板的镜像安装差异由 APP_BoardConfig
  * 转换为 BSP 原始方向，主控不需要感知板的安装方向。
  *
  * 当前阶段只在收到新的 APP_CAN_CMD_ACTION_EXECUTE 帧后提交执行器命令。通信超时停机、
  * CRC 算法和完整状态机已预留，待协议节拍与安全策略确认后再启用。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "APP_Data.h"
#include "APP_BoardConfig.h"
#include "APP_CanProtocol.h"
#include "BSP_bldc_6step.h"
#include "BSP_fdcan.h"
#include "BSP_servo.h"
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define APP_CAN_ID_FIELD_MASK ((uint32_t)0xFFU)
#define APP_CAN_CMD_FIELD_MASK ((uint32_t)0x1FU)
#define APP_CAN_COMMAND_TIMEOUT_MS ((uint32_t)100U)

/* Private variables ---------------------------------------------------------*/
static volatile uint8_t g_app_command_pending;
static uint32_t g_app_last_command_tick_ms;

/* Private function prototypes ----------------------------------------------*/
static uint8_t APP_CAN_GetTargetId(uint32_t identifier);
static uint8_t APP_CAN_GetCommand(uint32_t identifier);
static uint8_t APP_CAN_IsFrameForThisBoard(uint32_t identifier);
static uint8_t APP_CAN_CommitRxFrame(const BSP_FDCAN_RxFrame_t *frame);
static BLDC_Direction_t APP_Board_ResolveMotorDirection(uint8_t reverse_requested,
                                                        uint8_t direction_inverted);
static void APP_Board_StopMotor(APP_MotorChannel_t channel);
static void APP_Board_SetMotor(APP_MotorChannel_t channel,
                               uint16_t duty,
                               uint16_t step_period_ms,
                               BLDC_Direction_t direction);
static void APP_Board_ApplyOneMotorCommand(const FD_CAN_BLDC_cmd_t *command,
                                           APP_MotorChannel_t channel,
                                           uint8_t direction_inverted);

/* Exported variables --------------------------------------------------------*/
FDCAN_Data_RX_Buf_t g_Latest_RX_Data; /*!< 最新 CAN 下行控制数据 */
FDCAN_Data_TX_Buf_t g_Latest_TX_Data; /*!< 最新 CAN 上行状态数据 */

/* Private functions ---------------------------------------------------------*/
/**
  * @brief  从 29-bit 扩展帧 ID 中提取目标节点 ID
  * @param  identifier FDCAN 扩展帧 ID
  * @retval 目标节点 ID
  */
static uint8_t APP_CAN_GetTargetId(uint32_t identifier)
{
    return (uint8_t)((identifier >> APP_CAN_SHIFT_TARGET_ID) & APP_CAN_ID_FIELD_MASK);
}

/**
  * @brief  从 29-bit 扩展帧 ID 中提取命令字
  * @param  identifier FDCAN 扩展帧 ID
  * @retval 命令字
  */
static uint8_t APP_CAN_GetCommand(uint32_t identifier)
{
    return (uint8_t)((identifier >> APP_CAN_SHIFT_COMMAND) & APP_CAN_CMD_FIELD_MASK);
}

/**
  * @brief  判断帧目标是否为本板或广播
  * @param  identifier FDCAN 扩展帧 ID
  * @retval 1 表示可由本板处理，0 表示丢弃
  */
static uint8_t APP_CAN_IsFrameForThisBoard(uint32_t identifier)
{
    uint8_t target_id = APP_CAN_GetTargetId(identifier);
    const APP_BoardConfig_t *config = APP_BoardConfig_Get();

    if ((target_id == config->node_id) || (target_id == APP_CAN_NODE_ID_BROADCAST))
    {
        return 1U;
    }

    return 0U;
}

/**
  * @brief  将通过基础校验的原始 CAN 帧提交为最新执行命令
  * @param  frame BSP FDCAN 原始帧
  * @retval 1 表示已提交执行命令，0 表示未提交
  * @note   APP_CAN_CMD_STATUS_QUERY 只作为反馈触发预留，不更新执行器缓存。
  */
static uint8_t APP_CAN_CommitRxFrame(const BSP_FDCAN_RxFrame_t *frame)
{
    uint8_t command;

    if (frame == 0)
    {
        return 0U;
    }

    if (frame->data_length != FDCAN_DLC_BYTES_64)
    {
        return 0U;
    }

    if (APP_CAN_IsFrameForThisBoard(frame->identifier) == 0U)
    {
        return 0U;
    }

    command = APP_CAN_GetCommand(frame->identifier);
    if (command == APP_CAN_CMD_STATUS_QUERY)
    {
        /* TODO: 后续反馈任务冻结后，在这里置位立即上报请求。 */
        return 0U;
    }

    if (command != APP_CAN_CMD_ACTION_EXECUTE)
    {
        return 0U;
    }

    /* TODO: CRC 算法冻结后，在提交前校验 frame->data。 */
    memcpy(&g_Latest_RX_Data, frame->data, sizeof(g_Latest_RX_Data));
    g_app_command_pending = 1U;
    g_app_last_command_tick_ms = HAL_GetTick();

    return 1U;
}

/**
  * @brief  将车辆级方向转换为 BSP 原始电机方向
  * @param  reverse_requested CAN Flags 中的车辆后退请求，非 0 表示后退
  * @param  direction_inverted 板级镜像修正，非 0 表示反转 BSP 方向
  * @retval BLDC_DIR_FORWARD 或 BLDC_DIR_REVERSE
  */
static BLDC_Direction_t APP_Board_ResolveMotorDirection(uint8_t reverse_requested,
                                                        uint8_t direction_inverted)
{
    uint8_t bsp_reverse = (uint8_t)((reverse_requested != 0U) ^
                                    (direction_inverted != 0U));

    return (bsp_reverse != 0U) ? BLDC_DIR_REVERSE : BLDC_DIR_FORWARD;
}

/**
  * @brief  按板级通道请求单路 BLDC 软停止
  * @param  channel APP_MOTOR_CHANNEL_A 或 APP_MOTOR_CHANNEL_B
  */
static void APP_Board_StopMotor(APP_MotorChannel_t channel)
{
    if (channel == APP_MOTOR_CHANNEL_A)
    {
        BSP_BLDC_6Step_StopMotorA();
    }
    else
    {
        BSP_BLDC_6Step_StopMotorB();
    }
}

/**
  * @brief  按板级通道下发开环六步换相命令
  * @param  channel APP_MOTOR_CHANNEL_A 或 APP_MOTOR_CHANNEL_B
  * @param  duty PWM duty 计数值
  * @param  step_period_ms 每步换相间隔，单位 ms
  * @param  direction BSP 原始电机方向
  */
static void APP_Board_SetMotor(APP_MotorChannel_t channel,
                               uint16_t duty,
                               uint16_t step_period_ms,
                               BLDC_Direction_t direction)
{
    if (channel == APP_MOTOR_CHANNEL_A)
    {
        BSP_BLDC_6Step_SetMotorA(duty, step_period_ms, direction);
    }
    else
    {
        BSP_BLDC_6Step_SetMotorB(duty, step_period_ms, direction);
    }
}

/**
  * @brief  解析并应用一个 16 字节 BLDC 下行命令块
  * @param  command 指向下行电机命令块
  * @param  channel 该命令块映射的 BSP BLDC 通道
  * @param  direction_inverted 当前板的镜像方向修正
  * @note   当前只处理停止、开环六步、急停和清急停；闭环字段仍为预留。
  */
static void APP_Board_ApplyOneMotorCommand(const FD_CAN_BLDC_cmd_t *command,
                                           APP_MotorChannel_t channel,
                                           uint8_t direction_inverted)
{
    BLDC_Direction_t direction;

    if (command == 0)
    {
        return;
    }

    /* 1. 清急停标志优先处理，但 BSP 只会在零目标且无故障时解除锁存。 */
    if ((command->Flags & FD_CAN_BLDC_FLAG_CLEAR_ESTOP) != 0U)
    {
        BSP_BLDC_6Step_ClearEStop();
    }

    /* 2. 任意电机块请求急停时，立即关断板上 A/B 两路电机。 */
    if (command->Mode == FD_CAN_BLDC_MODE_ESTOP)
    {
        BSP_BLDC_6Step_EStop();
        return;
    }

    /* 3. 停止、未使能或未知模式统一按单路软停止处理。 */
    if ((command->Mode == FD_CAN_BLDC_MODE_STOP) ||
        ((command->Flags & FD_CAN_BLDC_FLAG_ENABLE) == 0U) ||
        (command->Mode != FD_CAN_BLDC_MODE_OPEN_LOOP))
    {
        APP_Board_StopMotor(channel);
        return;
    }

    /* 4. 把车辆级前后方向转换为当前板对应的 BSP 原始方向。 */
    direction = APP_Board_ResolveMotorDirection(
        (uint8_t)(command->Flags & FD_CAN_BLDC_FLAG_REVERSE),
        direction_inverted);

    /* 5. duty 和换相周期的最终限幅由 BLDC BSP 负责。 */
    APP_Board_SetMotor(channel,
                       command->Duty,
                       command->Step_Period_ms,
                       direction);
}

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  初始化板级应用数据
  * @note   必须在启动 FDCAN 接收中断前调用，避免初始化覆盖新接收的数据。
  */
void APP_Board_Data_Init(void)
{
    memset(&g_Latest_RX_Data, 0, sizeof(g_Latest_RX_Data));
    memset(&g_Latest_TX_Data, 0, sizeof(g_Latest_TX_Data));

    g_Latest_RX_Data.Motor1.Mode = FD_CAN_BLDC_MODE_STOP;
    g_Latest_RX_Data.Motor2.Mode = FD_CAN_BLDC_MODE_STOP;
    g_app_command_pending = 0U;
    g_app_last_command_tick_ms = HAL_GetTick();
}

/**
  * @brief  从 BSP FDCAN 原始缓存中处理一帧，并在合法时提交为新执行命令
  * @note   超时停机策略暂时只保留时间戳，不在本阶段触发停机。
  */
void APP_CAN_ProcessRx_Task(void)
{
    BSP_FDCAN_RxFrame_t frame;

    if (BSP_FDCAN_TryReadRxFrame(&frame) == 0U)
    {
        return;
    }

    (void)APP_CAN_CommitRxFrame(&frame);

    /* TODO: 使用 APP_CAN_COMMAND_TIMEOUT_MS 和 g_app_last_command_tick_ms 实现通信超时停机。 */
    (void)APP_CAN_COMMAND_TIMEOUT_MS;
    (void)g_app_last_command_tick_ms;
}

/**
  * @brief  将当前下行帧中的 Motor1/Motor2 应用到板级 BLDC 通道
  */
void APP_Board_ApplyMotorCommand(void)
{
    const APP_BoardConfig_t *config = APP_BoardConfig_Get();

    APP_Board_ApplyOneMotorCommand(&g_Latest_RX_Data.Motor1,
                                   config->motor1_channel,
                                   config->motor1_direction_inverted);
    APP_Board_ApplyOneMotorCommand(&g_Latest_RX_Data.Motor2,
                                   config->motor2_channel,
                                   config->motor2_direction_inverted);
}

/**
  * @brief  板级反馈数据整理入口
  * @note   当前保留正式任务入口，上行状态组包将在后续阶段实现。
  */
void Board_Data_Recall_Task(void)
{
    /* TODO: CAN 协议与 APP 状态机冻结后填入 g_Latest_TX_Data。 */
}

/**
  * @brief  主循环板级命令任务
  * @note   只有 APP_CAN_ProcessRx_Task() 提交新执行命令后，才会下发 BLDC 和舵机。
  */
void Board_Main_Cmd_Task(void)
{
    const APP_BoardConfig_t *config = APP_BoardConfig_Get();

    if (g_app_command_pending == 0U)
    {
        return;
    }
    g_app_command_pending = 0U;

    /* 1. 应用新提交帧中的两路 BLDC 命令。 */
    APP_Board_ApplyMotorCommand();

    /* 2. 任一舵机槽有效时，使用本板固定 ID 发送两个同步写命令。 */
    if ((g_Latest_RX_Data.Servo1.ID != 0U) ||
        (g_Latest_RX_Data.Servo2.ID != 0U))
    {
        BSP_Servo_Cmd_t servo1_command = g_Latest_RX_Data.Servo1;
        BSP_Servo_Cmd_t servo2_command = g_Latest_RX_Data.Servo2;

        servo1_command.ID = config->servo1_id;
        servo2_command.ID = config->servo2_id;
        BSP_Servo_Sync_Write_2(&servo1_command, &servo2_command);
    }
}
