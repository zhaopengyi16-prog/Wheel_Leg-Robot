# APP / BSP API 边界

本文记录当前执行层的模块边界和公开 API。维护代码时先确认函数属于 APP 业务层还是 BSP 驱动层，避免协议解析、板级映射和底层外设互相耦合。

## 分层原则

- APP 负责协议、板级角色、命令缓存和任务调度。
- BSP 负责外设、执行器驱动和中断内最小缓存。
- APP 可以调用 BSP 公开 API。
- BSP 不读取 APP 全局业务数据，不解释整车动作。
- 中断回调不运行阻塞动作序列，不直接执行 CAN 业务决策。

## APP 层

### `APP_CanProtocol.h`

职责：

- 定义 29-bit FDCAN 扩展 ID 位段。
- 定义主控、前板、后板和广播节点 ID。
- 定义命令字和优先级。

边界：

- 只放协议常量，不操作 FDCAN 外设。
- BSP 需要组 ID 或配置过滤器时可以引用这些宏。

### `APP_BoardConfig.*`

公开 API：

| API | 说明 |
| --- | --- |
| `APP_BoardConfig_Get()` | 返回当前编译目标对应的板级配置 |

职责：

- 根据 `APP_BOARD_ROLE` 选择前板或后板。
- 提供当前节点 ID、舵机 ID、Motor1/2 到 BLDC A/B 的映射。
- 吸收后板镜像安装造成的方向反转。

边界：

- 不直接驱动电机和舵机。
- 不解析 CAN payload。
- 前后板差异只在这里表达，不复制两份源码。

### `APP_Data.*`

公开 API：

| API | 调用位置 | 说明 |
| --- | --- | --- |
| `APP_Board_Data_Init()` | 初始化阶段 | 清空 APP 收发缓存和任务状态 |
| `APP_CAN_ProcessRx_Task()` | 主循环 | 从 BSP FDCAN 原始缓存取帧并提交合法执行命令 |
| `Board_Main_Cmd_Task()` | 主循环 | 有新命令时分发 BLDC 和舵机 |
| `Board_Data_Recall_Task()` | 主循环 | 状态反馈占位 |

职责：

- 把 64 字节 CAN payload 映射为当前执行命令。
- 根据 `APP_BoardConfig` 选择执行器通道和方向。
- 只在收到新命令后更新执行器。

当前限制：

- 只提交 `APP_CAN_CMD_ACTION_EXECUTE`。
- `APP_CAN_CMD_STATUS_QUERY`、CRC、通信超时停机和状态反馈仍为预留。

## BSP 层

### `BSP_fdcan.*`

公开 API：

| API | 说明 |
| --- | --- |
| `User_FDCAN_Init()` | 配置本板 ID 和广播 ID 过滤器，启动 FDCAN 接收 |
| `BSP_FDCAN_Send_Packet(priority, command, target_id, payload)` | 发送固定 64 字节 CAN FD+BRS 扩展帧 |
| `BSP_FDCAN_TryReadRxFrame(frame)` | 主循环取出一帧 ISR 缓存的原始接收帧 |

职责：

- 配置 FDCAN 硬件过滤。
- 中断内检查帧类型和 DLC，并缓存原始 64 字节 payload。
- 发送时按 `APP_CanProtocol.h` 和 `APP_BoardConfig` 组装扩展 ID。

边界：

- 不直接写 `g_Latest_RX_Data`。
- 不驱动 BLDC 或舵机。
- 不完成 CRC、来源节点和业务状态机判断。

当前限制：

- `fdcan.c` 已使用 `ExtFiltersNbr=2`，但 `.ioc` 仍记录为 `1`，后续需同步。

### `BSP_servo.*`

公开 API：

| API | 说明 |
| --- | --- |
| `BSP_Servo_Set_Status_Targets(id1, id2)` | 配置当前板接收反馈的两个舵机 ID |
| `BSP_Servo_Start_DMA_Rx_Init()` | 启动 USART1 Receive-to-IDLE DMA 接收 |
| `BSP_Servo_Sync_Write_2(cmd1, cmd2)` | 同步写入两个舵机命令 |

职责：

- 维护 USART1 半双工收发方向。
- 执行两个舵机的同步写。
- 在 DMA 回包中按目标 ID 写入 BSP 内部反馈缓存。

边界：

- 不依赖 `g_Latest_TX_Data`。
- 不判断整车动作语义。
- 不在无新命令时重复发送。

当前限制：

- 回包字段和反馈语义仍待确认。
- 舵机机械安全范围仍待确认。

### `BSP_bldc_6step.*`

公开 API：

| API | 说明 |
| --- | --- |
| `BSP_BLDC_6Step_Init()` | 初始化 A/B 两路 PWM、GPIO 和内部状态 |
| `BSP_BLDC_6Step_Task_1ms()` | TIM6 中断内执行 1 ms 调度 |
| `BSP_BLDC_6Step_SetMotorA/B(duty, step_period_ms, dir)` | 更新 A/B 开环六步命令 |
| `BSP_BLDC_6Step_StopMotorA/B()` | 请求单路软停止 |
| `BSP_BLDC_6Step_EStop()` | A/B 立即关断并锁存急停 |
| `BSP_BLDC_6Step_ClearEStop()` | 清除急停锁存 |
| `BSP_BLDC_6Step_CanTimeoutStop()` | 通信超时停机入口，当前等同急停 |
| `BSP_BLDC_6Step_GetStatusA/B(status)` | 读取软件状态快照 |

职责：

- 驱动 TIM1/TIM8 三路 PWM 和低侧 GPIO。
- 维护 A/B 两路开环六步换相状态机。
- 执行软启动、软停止、方向切换和急停锁存。

边界：

- `duty` 是 PWM 计数值，不是百分比。
- 输出状态不等同真实速度、电流或位置反馈。
- APP 不应直接调用底层相位写入函数。

### `BSP_5600iic.*`

公开 API：

| API | 说明 |
| --- | --- |
| `AS5600_Read_Raw_Angle_Soft()` | 通过软件 I2C 读取 AS5600 原始角度 |

当前定位：

- 非当前执行层主线。
- 后续进入编码器或 FOC 阶段前再恢复维护。

### `BSP_foc_openloop.*`

当前定位：

- 历史 FOC/测试代码。
- 当前主流程不调用。
- 不作为当前执行层已验证能力。

## 当前调用关系

```text
main.c
  -> APP_Board_Data_Init()
  -> APP_BoardConfig_Get()
  -> User_FDCAN_Init()
  -> BSP_Servo_Set_Status_Targets()
  -> BSP_Servo_Start_DMA_Rx_Init()
  -> BSP_BLDC_6Step_Init()
  -> APP_CAN_ProcessRx_Task()
  -> Board_Main_Cmd_Task()
  -> Board_Data_Recall_Task()

TIM6 IRQ
  -> BSP_BLDC_6Step_Task_1ms()

FDCAN RX IRQ
  -> BSP 原始帧缓存

USART1 DMA RX
  -> BSP 舵机反馈缓存
```

## 后续 API 整理项

- 将 `BLDC_SetPhase_A/B()` 下沉为 BSP 私有接口，或明确标记为受控调试接口。
- 给舵机同步写接口补充返回值，便于 APP 判断 UART 发送失败。
- 明确 AS5600 读取失败返回方式。
- 反馈任务冻结后，补充 APP 到 FDCAN 上行发送 API 的调用规范。
