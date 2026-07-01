# 通信协议

## 当前资料

当前通信协议以以下资料为基础整理：

- `docs/FDCAN-communicate text/轮足机器狗通讯协议文档.docx`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Inc/APP_CanProtocol.h`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Inc/BSP_fdcan.h`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Inc/BSP_Robot_types.h`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Src/BSP_fdcan.c`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Src/APP_Data.c`
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/Core/Src/fdcan.c`

本文档以当前源码实际行为为准，用于覆盖仓库内旧版通信资料中与现状不一致的部分。无法从源码或用户确认的信息继续写“待确认”。

## 更新记录

| 版本 | 日期 | 变更内容 | 依据 |
| --- | --- | --- | --- |
| V1.0 | 2026-03-12 | 初版协议文档 | `docs/FDCAN-communicate text/轮足机器狗通讯协议文档.*` |
| V1.1 | 2026-03-20 | 增加上行数据帧说明 | `docs/FDCAN-communicate text/轮足机器狗通讯协议文档.*` |
| V1.2 | 2026-06-21 | 以当前 STM32 源码为准重写协议说明，明确当前为开环六步换相控制协议，并补充现状差异与限制 | 本仓库 `firmware` 当前源码 |

## 协议概览

当前工程采用以下通信约束：

- 总线外设：`FDCAN1`
- 帧格式：扩展帧 `29-bit ID`
- CAN FD：开启
- BRS：开启
- 数据长度：`64 Bytes`
- 字节序：小端
- 浮点数：`IEEE 754` 单精度

从 `fdcan.c` 和 `.ioc` 当前配置可确认：

- 仲裁段位率约为 `1 Mbps`
- 数据段当前参数与仲裁段相同，实际数据段位率当前也约为 `1 Mbps`
- 虽然已启用 `FDCAN_FRAME_FD_BRS` 和 `FDCAN_BRS_ON`，但当前源码配置并未把数据段提速到旧版资料中的 `4 Mbps`

## 适用范围

当前协议用于：

- 主控与前驱动板/后驱动板之间的 64 字节 FDCAN 控制与状态交互
- 每块驱动板的 2 路轮电机命令下发
- 每块驱动板的 2 路舵机命令下发

当前协议不应表述为：

- 闭环 FOC 控制协议
- 已完成整车同步控制验证的正式协议
- 已完成心跳、超时、CRC 和多板同步机制验证的协议

以上内容在当前源码中仍为待完善或待确认。

## 扩展帧 ID 分配

当前源码在 `APP_CanProtocol.h` 中定义的 29 位扩展帧 ID 架构如下：

| 字段 | 位段 | 位宽 | 当前定义 |
| --- | --- | --- | --- |
| Priority | `[28:26]` | 3 bit | 优先级 |
| Command | `[25:21]` | 5 bit | 命令字 |
| Target_ID | `[20:13]` | 8 bit | 目标板地址 |
| Source_ID | `[12:5]` | 8 bit | 发送方地址 |
| Reserved | `[4:0]` | 5 bit | 预留 |

### 节点地址

| 名称 | 值 | 说明 |
| --- | --- | --- |
| `APP_CAN_NODE_ID_HOST` | `0x00` | 主控 |
| `APP_CAN_NODE_ID_FRONT_DRIVE` | `0x01` | 前驱动板 |
| `APP_CAN_NODE_ID_REAR_DRIVE` | `0x02` | 后驱动板 |
| `APP_CAN_NODE_ID_BROADCAST` | `0xFF` | 广播地址 |

### 命令字

| 名称 | 值 | 方向 | 说明 |
| --- | --- | --- | --- |
| `APP_CAN_CMD_ACTION_EXECUTE` | `0x00` | 下行 | 动作执行 |
| `APP_CAN_CMD_STATUS_QUERY` | `0x01` | 下行 | 状态查询 |
| `APP_CAN_CMD_REALTIME_FB` | `0x10` | 上行 | 实时反馈 |
| `APP_CAN_CMD_HARDWARE_ALARM` | `0x11` | 上行 | 硬件报警 |

### 优先级

| 名称 | 值 | 说明 |
| --- | --- | --- |
| `APP_CAN_PRIORITY_REALTIME` | `0x00` | 实时/紧急 |
| `APP_CAN_PRIORITY_CONTROL` | `0x01` | 常规控制 |
| `APP_CAN_PRIORITY_FEEDBACK` | `0x02` | 状态反馈 |
| `APP_CAN_PRIORITY_CONFIG` | `0x05` | 参数配置 |
| `APP_CAN_PRIORITY_HEARTBEAT` | `0x07` | 心跳 |

### 当前源码限制

- 当前节点 ID 由 `APP_BoardConfig.*` 提供
- 默认编译角色为前板；后板通过编译宏 `APP_BOARD_ROLE=APP_BOARD_ROLE_REAR` 选择，无需手动修改 FDCAN 源码
- 当前接收路径已根据 `Target_ID` 做硬件过滤：接收本板节点 ID 与广播 ID
- APP 层当前只将 `APP_CAN_CMD_ACTION_EXECUTE` 提交为执行器命令；`APP_CAN_CMD_STATUS_QUERY` 暂时预留为反馈触发
- `Source_ID` 和 `CRC_code` 的完整校验仍待协议冻结后补充

## 当前接收与发送行为

### 发送

当前 `BSP_FDCAN_Send_Packet()` 的实际行为为：

- 使用 29 位扩展 ID
- 固定发送 `64 Bytes`
- 固定使用 `FDCAN_FD_CAN`
- 固定开启 `BRS`
- 发送负载直接把 `FDCAN_Data_TX_Buf_t` 结构体按内存布局发出

### 接收

当前 `HAL_FDCAN_RxFifo0Callback()` 的实际行为为：

- 检查扩展帧、数据帧和 DLC 是否为 `64 Bytes`
- 不在中断内执行业务解析
- 不在中断内直接下发执行器
- 收到后 `memcpy` 到 BSP 原始帧缓存

当前 `APP_CAN_ProcessRx_Task()` 的实际行为为：

- 从 `BSP_FDCAN_TryReadRxFrame()` 读取一帧原始缓存
- 软件复查目标地址是否为本板或广播
- 检查命令字
- 只有 `APP_CAN_CMD_ACTION_EXECUTE` 会提交到全局 `g_Latest_RX_Data`
- `APP_CAN_CMD_STATUS_QUERY` 暂时只作为反馈触发预留，不更新执行器命令缓存
- 不校验源地址
- 不校验 `CRC_code`

### 过滤器现状

当前 `User_FDCAN_Init()` 中：

- 配置 2 个扩展帧过滤器
- 过滤器 0：`Target_ID == 当前板 node_id`
- 过滤器 1：`Target_ID == APP_CAN_NODE_ID_BROADCAST`
- 两个过滤器均使用 `0xFF << APP_CAN_SHIFT_TARGET_ID` 作为目标 ID 掩码
- 全局过滤器拒收未匹配帧和远程帧

因此，当前前板/后板/广播帧的基础接收边界已经在硬件过滤器中建立；来源节点、CRC 和完整命令语义仍由后续协议层继续完善。

## 下行数据帧

当前下行帧以 `FDCAN_Data_RX_Buf_t` 为准，`#pragma pack(push, 1)` 下总长度为 `64 Bytes`。

### 下行总帧布局

| 字节位置 | 长度 | 字段 | 类型 | 当前说明 |
| --- | --- | --- | --- | --- |
| `0` | 1 | `Mode` | `uint8_t` | 整板模式，具体枚举待确认 |
| `1` | 1 | `Occupy_byte[0]` | `uint8_t` | 占位 |
| `2-17` | 16 | `Motor1` | `FD_CAN_BLDC_cmd_t` | 第 1 个电机指令块 |
| `18-33` | 16 | `Motor2` | `FD_CAN_BLDC_cmd_t` | 第 2 个电机指令块 |
| `34-43` | 10 | `Servo1` | `BSP_Servo_Cmd_t` | 第 1 个舵机指令块 |
| `44-53` | 10 | `Servo2` | `BSP_Servo_Cmd_t` | 第 2 个舵机指令块 |
| `54` | 1 | `Error_code` | `uint8_t` | 保留/错误码，当前主流程未使用 |
| `55` | 1 | `CRC_code` | `uint8_t` | 预留校验位，当前源码未校验 |
| `56-63` | 8 | `Reserve` | `uint8_t[8]` | 预留 |

### 当前与旧版资料差异

旧版通信资料中的下行帧头部使用 `1 + 3` 字节对齐，并把舵机区定义为两个 `float` 位置值。当前源码不是该布局，现已改为：

- 头部只有 `2` 字节
- 电机块从字节 `2` 开始，不是字节 `4`
- 舵机区采用两个 `10` 字节舵机命令块，不是两个 `float`

后续若主控仍按旧版资料发帧，会与当前源码解析结果不一致。

## 下行 BLDC 电机指令块

当前每个下行电机块长度固定为 `16 Bytes`，以 `FD_CAN_BLDC_cmd_t` 为准。

| 偏移 | 长度 | 字段 | 类型 | 当前用途 |
| --- | --- | --- | --- | --- |
| `+0` | 1 | `Mode` | `uint8_t` | 电机模式 |
| `+1` | 1 | `Flags` | `uint8_t` | 控制标志位 |
| `+2-3` | 2 | `Duty` | `uint16_t` | 六步换相 PWM 占空比计数值 |
| `+4-5` | 2 | `Step_Period_ms` | `uint16_t` | 每一步换相间隔，单位 `ms` |
| `+6-7` | 2 | `Limit` | `uint16_t` | 预留限幅参数，当前主流程未使用 |
| `+8-11` | 4 | `Target` | `float` | 预留字段，当前不作为闭环目标解释 |
| `+12-15` | 4 | `Param` | `float` | 预留字段，当前不作为闭环参数解释 |

### 当前 Mode 定义

| 值 | 宏定义 | 当前说明 |
| --- | --- | --- |
| `0` | `FD_CAN_BLDC_MODE_STOP` | 停止/空闲 |
| `1` | `FD_CAN_BLDC_MODE_OPEN_LOOP` | 开环六步换相 |
| `3` | `FD_CAN_BLDC_MODE_ESTOP` | 急停锁存 |

### 当前 Flags 定义

| 位 | 宏定义 | 当前说明 |
| --- | --- | --- |
| bit0 | `FD_CAN_BLDC_FLAG_ENABLE` | 使能运行 |
| bit1 | `FD_CAN_BLDC_FLAG_REVERSE` | 反向 |
| bit2 | `FD_CAN_BLDC_FLAG_CLEAR_ESTOP` | 清除急停锁存 |

### 当前源码中的执行语义

当前 `APP_Board_ApplyOneMotorCommand()` 的行为为：

- 若 `Flags.bit2` 置位，则先调用清急停
- 若 `Mode == ESTOP`，则立即进入急停
- 若 `Mode == STOP` 或 `ENABLE == 0`，则停对应电机
- 若 `Mode != OPEN_LOOP`，则停对应电机
- 若 `Mode == OPEN_LOOP` 且 `ENABLE == 1`，则调用 `BSP_BLDC_6Step_SetMotorA/B(Duty, Step_Period_ms, dir)`

### 当前协议语义说明

当前 BLDC 控制协议是开环六步换相协议，不是旧版资料中的以下闭环协议：

- 位置控制
- 速度闭环控制
- 力矩闭环控制
- `Kp/Kd/FF` 闭环参数下发

旧版资料中 `Target`、`Kp / FF`、`Kd`、`Limit` 的闭环解释，不再适用于当前源码主流程。

## 下行舵机指令块

当前每个舵机块长度固定为 `10 Bytes`，以 `BSP_Servo_Cmd_t` 为准。

| 偏移 | 长度 | 字段 | 类型 | 当前说明 |
| --- | --- | --- | --- | --- |
| `+0` | 1 | `ID` | `uint8_t` | 舵机 ID |
| `+1` | 1 | `Accel` | `uint8_t` | 加速度 |
| `+2-3` | 2 | `Target_Pos` | `int16_t` | 目标位置 |
| `+4-5` | 2 | `Running_Time` | `uint16_t` | 运行时间 |
| `+6-7` | 2 | `Running_Speed` | `uint16_t` | 运行速度 |
| `+8` | 1 | `Mode` | `uint8_t` | 舵机模式 |
| `+9` | 1 | `Reserved` | `uint8_t` | 占位 |

当前 `Board_Main_Cmd_Task()` 只在 `APP_CAN_ProcessRx_Task()` 提交新的 `APP_CAN_CMD_ACTION_EXECUTE` 后下发执行器命令。舵机 ID 非 0 时调用 `BSP_Servo_Sync_Write_2()` 下发两个舵机命令；没有新命令时不会在主循环中重复刷写同一帧。

## 上行数据帧

当前上行帧以 `FDCAN_Data_TX_Buf_t` 为准，`#pragma pack(push, 1)` 下总长度为 `64 Bytes`。

### 上行总帧布局

| 字节位置 | 长度 | 字段 | 类型 | 当前说明 |
| --- | --- | --- | --- | --- |
| `0` | 1 | `Mode` | `uint8_t` | 整板状态，具体枚举待确认 |
| `1` | 1 | `Occupy_byte[0]` | `uint8_t` | 占位 |
| `2-17` | 16 | `Motor1` | `FD_CAN_BLDC_Status_t` | 第 1 个电机状态块 |
| `18-33` | 16 | `Motor2` | `FD_CAN_BLDC_Status_t` | 第 2 个电机状态块 |
| `34-41` | 8 | `Servo1` | `FD_CAN_SERVO_Status_t` | 第 1 个舵机状态块 |
| `42-49` | 8 | `Servo2` | `FD_CAN_SERVO_Status_t` | 第 2 个舵机状态块 |
| `50` | 1 | `Error_code` | `uint8_t` | 错误码 |
| `51` | 1 | `CRC_code` | `uint8_t` | 预留校验位 |
| `52-63` | 12 | `Reserve` | `uint8_t[12]` | 预留 |

### 上行 BLDC 状态块

当前每个 BLDC 状态块长度固定为 `16 Bytes`，以 `FD_CAN_BLDC_Status_t` 为准。

| 偏移 | 长度 | 字段 | 类型 | 当前说明 |
| --- | --- | --- | --- | --- |
| `+0` | 1 | `Mode` | `uint8_t` | 当前电机模式 |
| `+1` | 1 | `Occupy_byte[0]` | `uint8_t` | 占位 |
| `+2-5` | 4 | `Actual_Angle` | `float` | 当前角度，实际来源待确认 |
| `+6-9` | 4 | `Actual_speed` | `float` | 当前速度，实际来源待确认 |
| `+10-13` | 4 | `Actual_current` | `float` | 当前电流，实际来源待确认 |
| `+14-15` | 2 | `Reserve` | `uint8_t[2]` | 预留 |

### 上行状态现状

虽然上行结构体已经定义，但当前源码中：

- `g_Latest_TX_Data` 已实例化
- 上行打包逻辑仍待完善
- BLDC 真实角度、真实速度、真实电流的反馈来源仍待确认

因此，当前不能把上行状态描述为“已完成真实闭环量测回传”。

## 前后板与广播控制说明

从当前源码可确认的节点设计意图为：

- 主控下发单播帧给前板或后板
- 主控下发广播帧给两块板
- 前后板共享同构 64 字节帧布局

当前源码现状：

- 前板、后板通过 Keil Target 中的 `APP_BOARD_ROLE=1/2` 区分，节点 ID 分别为 `0x01` 和 `0x02`
- 当前 `User_FDCAN_Init()` 已配置 2 个扩展帧过滤器，接收本板节点 ID 与广播 ID
- `APP_CAN_ProcessRx_Task()` 会在 APP 层复查目标地址是否为本板或广播
- 当前未实现“前板缓存一帧、后板缓存一帧、再统一提交”的同步机制

因此，如果主控采用“两帧分别控制前后板”的方式，现阶段存在不同步可能。当前文档只确认该风险存在，不把“两板严格同步”写成既成事实。

## 校验、超时与安全保护现状

### 已存在

- 帧长度检查：只接收 `64 Bytes`
- BLDC 急停接口：已存在
- BLDC 清急停接口：已存在
- BLDC CAN 超时停机接口：已预留

### 当前未落实到 FDCAN 主流程

- `CRC_code` 校验
- `Check Sum` 校验
- 接收序号
- 主控时间戳
- 生效时刻同步
- 前后板提交同步
- 接收来源合法性校验
- 通信超时正式状态机

上述项目当前均不应写成已实现功能。

## 当前源码与旧版资料差异汇总

| 项目 | 旧版资料 | 当前源码 |
| --- | --- | --- |
| 数据段位率 | `4 Mbps` | 当前配置约 `1 Mbps` |
| 下行头部对齐 | `1 + 3` 字节 | `1 + 1` 字节 |
| Motor1 起始偏移 | `4` | `2` |
| Motor2 起始偏移 | `20` | `18` |
| 舵机下行区 | 2 个 `float` 目标值 | 2 个 `10` 字节舵机命令块 |
| BLDC 模式语义 | 位置/速度/力矩闭环 | 开环六步换相/停止/急停 |
| 闭环参数 | `Kp/Kd/FF` 生效 | 当前未作为主流程闭环参数解释 |
| 目标地址过滤 | 资料设计意图存在 | 当前已按本板节点 ID 与广播 ID 配置硬件过滤，`.ioc` 中 `ExtFiltersNbr=1` 仍需同步为源码当前使用的 `2` |
| 校验 | 资料中有校验位 | 当前接收主流程未校验 |

## 当前协议版本结论

当前仓库源码对应的通信协议应视为：

- 基于 `64 Bytes CAN FD` 固定帧
- 使用扩展帧 ID 寻址
- 面向前/后双驱动板
- 轮电机采用开环六步换相命令块
- 舵机采用 `10 Bytes` 指令块
- 上下行结构体均已固定到源码

如后续继续修改主控或固件协议，应优先同步更新本文档，并在 [版本兼容矩阵](VERSION_COMPATIBILITY.md) 中更新通信协议版本。
