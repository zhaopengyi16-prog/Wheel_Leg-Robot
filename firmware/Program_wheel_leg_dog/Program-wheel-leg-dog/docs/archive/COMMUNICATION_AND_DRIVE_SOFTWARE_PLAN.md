# 通信交互与驱动软件计划书

本文用于规划当前 STM32 双驱动板固件的通信交互和驱动接入方案。本文只记录从仓库、源码、协议原文和用户说明可确认的信息；无法确认的硬件参数、接线关系、控制周期和实验结论统一写“待确认”。

前后板安装、BLDC 方向和舵机位置的确认过程见 [前后驱动板映射确认记录](BOARD_MAPPING_CONFIRMATION.md)。

## 目标

下一阶段目标不是重写现有协议，而是在保留 64 字节固定帧和 `memcpy` 快速映射思路的基础上，把通信、命令分发、电机驱动、舵机驱动、状态反馈和安全保护拆清楚。

当前系统采用分布式架构：

- 主控通过 FDCAN 与前驱动板、后驱动板通信。
- 每块驱动板控制 2 个轮子电机和 2 个垂直关节舵机。
- 轮子电机当前由 CAN 命令目标接入开环六步换相驱动。
- 舵机负责连杆垂直关节，现有舵机数据块和同步写入链路已能动作。
- 前后两块板属于镜像关系，前后板的电机/舵机编号、方向和几何含义需要通过节点配置区分。

## 当前可确认进度

- FDCAN 外设已启用，当前配置为 FD+BRS、扩展帧、64 字节数据长度。
- `User_FDCAN_Init()` 已配置本板节点 ID 与广播 ID 两个扩展帧过滤器、启动 FDCAN 并开启 RX FIFO0 新消息中断。
- `HAL_FDCAN_RxFifo0Callback()` 当前可以接收 64 字节扩展数据帧，并 `memcpy` 到 BSP 原始帧缓存。
- `APP_CAN_ProcessRx_Task()` 当前从 BSP 原始缓存取帧，只有合法 `APP_CAN_CMD_ACTION_EXECUTE` 才提交到 `g_Latest_RX_Data`。
- `Board_Main_Cmd_Task()` 当前只在新命令提交后下发 BLDC 和舵机，不再每个主循环重复刷写同一帧。
- `BSP_FDCAN_Send_Packet()` 当前可以按优先级、命令字、目标地址和本机地址组装 29-bit 扩展 ID，并发送 64 字节上行结构。
- `BSP_Servo_Sync_Write_2()` 已能把两个舵机命令同步写入半双工串口总线。
- `BSP_BLDC_6Step_SetMotorA/B(duty, step_period_ms, dir)` 已能驱动 A/B 两路开环六步换相电机。
- TIM6 1ms 中断当前只调度 `BSP_BLDC_6Step_Task_1ms()`，这是合理边界。
- 当前 `main.c` 已移除临时前驱测试，初始化 APP 数据后只调用板级命令任务。
- `APP_Dance.*`、`APP_Jump.*` 和 `APP_Data.c` 内 Test/Sequence 动作代码已删除。
- `APP_BoardConfig.*` 已接入节点 ID、舵机 ID、Motor1/2 通道和前后板镜像方向修正。

## 保留 memcpy 的原则

`memcpy` 适合本项目的原因：

- FDCAN 每帧固定 64 字节。
- 协议字段以小端、固定宽度字段为主。
- STM32 和主控端都可以按同一份结构体定义维护帧布局。
- 中断内复制 64 字节成本低，能快速把硬件 FIFO 数据转存出来。

后续应保留 `memcpy`，但要加上三个边界：

1. `memcpy` 只负责帧转存和结构体映射，不负责业务决策。
2. 结构体必须使用 `#pragma pack(push, 1)`，并用编译期断言确认总大小和关键字段偏移。
3. CAN 中断里不直接驱动电机和舵机，只置位“收到新命令”的标志，由主循环任务处理。

推荐形态：

```c
typedef union
{
    uint8_t raw[64];
    FDCAN_DownFrame_t down;
    FDCAN_UpFrame_t up;
} FDCAN_Frame64_t;
```

中断中只做：

```c
memcpy(&g_can_rx_frame.raw[0], RxData, 64);
g_can_rx_meta.id = RxHeader.Identifier;
g_can_rx_meta.tick = HAL_GetTick();
g_can_rx_ready = 1;
```

主循环中再做 ID 解码、目标地址判断、校验、命令分发。

## 协议帧建议结构

协议原文确认每帧 64 字节，下行基础布局为：

| 字节 | 字段 | 长度 | 说明 |
| --- | --- | --- | --- |
| 0 | `Board_Cmd` | 1 | 整板命令 |
| 1-3 | `Header_Padding` | 3 | 固定填 0，4 字节对齐 |
| 4-19 | `Motor_1_Block` | 16 | 1/3 号轮子电机命令 |
| 20-35 | `Motor_2_Block` | 16 | 2/4 号轮子电机命令 |
| 36-43 | `Servo_Block_Area` | 8 | 舵机命令区域，现有舵机块已验证，实际布局需以当前可用结构为准 |
| 44-62 | `Reserved` | 19 | 心跳、超时、版本、调试等预留 |
| 63 | `Check_Sum` | 1 | 异或校验 |

注意：协议原文中的舵机块是 4 字节位置目标，但当前源码中的 `BSP_Servo_Cmd_t` 是已经验证可动作的舵机命令块。后续不建议盲目压回 4 字节，而应把“已验证舵机数据块”整理成正式协议版本。若主控端也已经按当前舵机块发送，则协议文档需要补充为实际版本。

## 电机数据块插入方案

电机数据块应放入每块板下行帧的两个 16 字节位置：

- `Motor_1_Block`：当前板第一个轮子电机。
- `Motor_2_Block`：当前板第二个轮子电机。

对于前板：

- `Motor_1_Block` 对应 BLDC A，即左前轮。
- `Motor_2_Block` 对应 BLDC B，即右前轮。
- BLDC A/B 正转对应车辆前进，反转对应车辆后退。
- 前板舵机为 ID01 左前、ID02 右前。

对于后板：

- `Motor_1_Block` 对应 BLDC A，即右后轮。
- `Motor_2_Block` 对应 BLDC B，即左后轮。
- BLDC A/B 正转对应车辆后退，反转对应车辆前进。
- 后板舵机为 ID03 右后、ID04 左后。

以上前后板映射和方向由用户于 2026-06-22 确认。前后驱动板硬件完全相同，后板相对前板镜像放置。

当前电机驱动是开环六步换相，不是闭环速度或力矩控制。因此电机命令块建议先定义为“兼容闭环字段、当前只使用开环字段”的结构。

推荐 16 字节电机命令块：

| 偏移 | 字段 | 类型 | 当前用途 |
| --- | --- | --- | --- |
| +0 | `Mode` | `uint8_t` | 0: stop/idle, 1: open-loop speed, 2: reserved position, 3: estop/disable |
| +1 | `Flags` | `uint8_t` | bit0: enable, bit1: reverse, bit2: clear estop，其余待确认 |
| +2~+3 | `Duty` | `uint16_t` | 当前开环 PWM duty 计数值 |
| +4~+5 | `Step_Period_ms` | `uint16_t` | 当前六步换相每步间隔，单位 ms |
| +6~+7 | `Limit` | `uint16_t` | 最大 duty 或限幅，具体含义待确认 |
| +8~+11 | `Target` | `float` | 后续速度/位置/力矩目标，当前可保留 |
| +12~+15 | `Param` | `float` | 后续 Kp/Kd/前馈或调试参数，当前可保留 |

这样插入的好处：

- 可以直接由 `memcpy` 映射出两个 16 字节电机块。
- 当前只需要 `Mode`、`Flags`、`Duty`、`Step_Period_ms` 就能接入 `BSP_BLDC_6Step_SetMotorA/B()`。
- 后续从开环六步换相升级到速度环或 FOC 时，不需要立刻改变 64 字节帧大结构。

当前命令到驱动的映射建议：

| `Mode` | `Flags.enable` | 驱动动作 |
| --- | --- | --- |
| 0 | 任意 | `BSP_BLDC_6Step_StopMotorX()` |
| 1 | 1 | `BSP_BLDC_6Step_SetMotorX(Duty, Step_Period_ms, dir)` |
| 1 | 0 | `BSP_BLDC_6Step_StopMotorX()` |
| 3 | 任意 | `BSP_BLDC_6Step_EStop()` |
| 其他 | 任意 | 不执行新动作，必要时进入安全停机 |

方向映射：

- `Flags.bit1 == 0` 映射 `BLDC_DIR_FORWARD`。
- `Flags.bit1 == 1` 映射 `BLDC_DIR_REVERSE`。
- 前后板镜像导致的方向反转不建议由主控每次猜，而应由每块板的节点配置统一处理。

## 分布式节点配置

建议为每块板建立一个编译期或运行期节点配置：

```c
typedef struct
{
    uint8_t node_id;
    uint8_t motor1_to_bldc_a;
    uint8_t motor2_to_bldc_b;
    int8_t motor1_dir_sign;
    int8_t motor2_dir_sign;
    uint8_t servo1_id;
    uint8_t servo2_id;
} Board_Config_t;
```

前板配置建议：

- `node_id = APP_CAN_NODE_ID_FRONT_DRIVE`
- `servo1_id = 1`
- `servo2_id = 2`
- Motor1 → BLDC A → 左前，Motor2 → BLDC B → 右前
- A/B 原始正转对应整车前进，方向修正符号为正

后板配置建议：

- `node_id = APP_CAN_NODE_ID_REAR_DRIVE`
- `servo1_id = 3`
- `servo2_id = 4`
- Motor1 → BLDC A → 右后，Motor2 → BLDC B → 左后
- A/B 原始反转对应整车前进，方向修正符号为反

这样主控可以发送同构命令，镜像差异由板端配置吸收。

## 软件分层建议

后续源码建议分成 5 层：

| 层级 | 建议模块 | 职责 |
| --- | --- | --- |
| HAL/BSP 通信层 | `BSP_fdcan.*` | FDCAN 初始化、收发 64 字节、ID 组装、ISR 转存 |
| 协议层 | `APP_CanProtocol.*` 或整理进 `APP_Data.*` | 64 字节结构体、校验、ID 解码、字段合法性检查 |
| 板级应用层 | `APP_BoardControl.*` | 整板模式、前后板配置、命令分发、反馈组包、超时保护 |
| 执行器层 | `BSP_bldc_6step.*`、`BSP_servo.*` | 电机和舵机实际驱动接口 |
| 板级配置 | `APP_BoardConfig.*` | 前后板角色、节点 ID、舵机 ID、电机通道和方向修正 |

主循环推荐结构：

```c
while (1)
{
    APP_CAN_ProcessRx_Task();     // 解析新 CAN 帧，更新目标命令
    APP_Board_ApplyCommand();     // 把目标命令下发到 BLDC 和 Servo
    APP_Board_SafetyTask();       // 通信超时、急停、故障保护
    APP_Board_FeedbackTask();     // 周期性组包并发送上行状态
}
```

TIM6 中断保持现状：

```c
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) {
        BSP_BLDC_6Step_Task_1ms();
    }
}
```

## CAN 接收处理流程

建议流程：

1. FDCAN ISR 收到 64 字节帧。
2. 检查 DLC 是否为 64。
3. `memcpy` 到双缓冲或单帧缓存。
4. 保存 `Identifier` 和 `HAL_GetTick()`。
5. 置位 `g_can_rx_ready`。
6. 主循环读取并清除 `g_can_rx_ready`。
7. 解码 ID：优先级、命令字、目标地址、发送方地址。
8. 判断目标地址是否等于本机或广播。
9. 计算 byte0~byte62 异或校验，并与 byte63 比较。
10. 校验通过后，根据命令字处理。

命令字建议：

- `APP_CAN_CMD_ACTION_EXECUTE`：执行电机/舵机命令。
- `APP_CAN_CMD_STATUS_QUERY`：立即回复状态。
- `APP_CAN_CMD_REALTIME_FB`：上行反馈，不作为下行控制处理。
- `APP_CAN_CMD_HARDWARE_ALARM`：上行报警，不作为普通下行控制处理。

## 电机命令应用流程

对每个电机块执行：

1. 检查 `Mode`。
2. 检查 `Flags.enable`。
3. 限幅 `Duty`，不能超过 `BLDC_6STEP_SAFE_DUTY_MAX` 和对应 TIM ARR。
4. 限幅 `Step_Period_ms`，不能低于 `BLDC_6STEP_MIN_STEP_PERIOD_MS`。
5. 根据节点配置修正方向。
6. 调用对应驱动：
   - `BSP_BLDC_6Step_SetMotorA(...)`
   - `BSP_BLDC_6Step_SetMotorB(...)`
   - `BSP_BLDC_6Step_StopMotorA/B()`
   - `BSP_BLDC_6Step_EStop()`

建议不要在协议解析层直接调用 BLDC。解析层只生成“目标命令”，应用层再下发，这样便于做超时、滤波和模式切换。

## 舵机命令应用流程

现有舵机链路已能动作，下一步只需接入正式调度：

1. 从 CAN 下行帧中取出舵机目标。
2. 按当前板配置填充实际舵机 ID。
3. 保留当前已验证的数据块格式。
4. 由主循环低频调用 `BSP_Servo_Sync_Write_2()`，不要放入 FDCAN 中断或 TIM6 中断。
5. 舵机发送周期建议先用保守值，具体周期待确认。

如果当前主控端已经使用 `BSP_Servo_Cmd_t` 这种 10 字节舵机块，应把协议文档升级为实际版本；如果主控端仍按原始 4 字节舵机目标发送，则需要在板端做“4 字节目标到 `BSP_Servo_Cmd_t`”的转换。

## 状态反馈帧

上行反馈建议周期发送，或在 `APP_CAN_CMD_STATUS_QUERY` 后立即发送。

反馈内容建议：

| 字段 | 来源 |
| --- | --- |
| `Board_State` | 板级状态机 |
| `Motor_1_State` | `BSP_BLDC_6Step_GetStatusA/B()` 映射 |
| `Motor_2_State` | `BSP_BLDC_6Step_GetStatusA/B()` 映射 |
| `Servo_1_Actual_Pos` | 舵机 DMA 回包缓存，当前已有 `g_Latest_TX_Data.Servo1` |
| `Servo_2_Actual_Pos` | 舵机 DMA 回包缓存，当前已有 `g_Latest_TX_Data.Servo2` |
| `Error_Code`/reserved | 通信超时、急停、FDCAN 错误、舵机错误、电机 fault |
| `Check_Sum` | byte0~byte62 异或 |

当前 BLDC 是开环六步，不应在反馈中宣称真实速度、真实位置或真实力矩已经闭环测得。可以反馈：

- 当前状态枚举。
- 当前方向。
- 当前 step。
- 当前 actual duty。
- 当前 target duty。
- 当前 step period。
- estop/fault 标志。

真实轮速、角度、电流：待确认。

## 安全策略

最低限度建议：

- 通信超时：超过设定时间未收到有效 `APP_CAN_CMD_ACTION_EXECUTE`，调用 `BSP_BLDC_6Step_CanTimeoutStop()`，舵机保持或回中策略待确认。
- 急停命令：收到急停模式或急停 flag，立即 `BSP_BLDC_6Step_EStop()`。
- 校验失败：丢弃本帧，不更新目标命令。
- 目标地址不匹配：丢弃本帧。
- 未知命令字：丢弃或回复错误状态。
- duty 和 step period 均必须限幅。
- 上电默认：电机停止，舵机默认中位或保持，具体待确认。

通信超时时间、舵机失联策略、上电默认姿态：待确认。

## 是否需要完善数据手册/协议文档

需要完善，但优先完善“软件协议说明”，不是盲目补硬件数据手册。

建议补充三份内容：

1. 协议实际布局表：把当前最终使用的 64 字节下行/上行布局写清楚，包括每个字段 offset、类型、单位、范围、默认值。
2. 节点映射表：前板/后板的 node id、电机 A/B 对应轮子、舵机 ID、方向镜像关系。
3. 安全和状态说明：Board_Cmd、Board_State、错误码、急停、超时、校验失败的处理规则。

硬件数据手册只需要在涉及 FDCAN 位时序、DRV8316 输入真值表、舵机串口协议、电源/保护链路时引用；未知硬件参数继续写待确认。

## 分阶段实施计划

### 阶段 1：协议结构固化

目标：让 64 字节结构体真正成为唯一协议入口。

计划：

- 整理 `BSP_Robot_types.h` 中上下行结构体。
- 保留 `#pragma pack(push, 1)`。
- 修正 padding 和字段命名，使 byte offset 与实际协议一致。
- 添加 64 字节大小检查。
- 添加关键字段 offset 检查。
- 明确当前舵机块采用“已验证舵机结构”还是“原始 4 字节目标结构”。

验证：

- Keil 编译通过。
- `sizeof(DownFrame)==64`。
- `sizeof(UpFrame)==64`。
- Motor1 offset 为 4，Motor2 offset 为 20。

### 阶段 2：FDCAN 接收边界整理

目标：ISR 只收包，不做业务。

计划：

- FDCAN 回调中保留 `memcpy`。
- 增加 RX ready 标志、源 ID、命令字、接收 tick。
- 不在回调里直接改电机/舵机状态。
- 主循环新增 `APP_CAN_ProcessRx_Task()`。

验证：

- 收到 64 字节后可置位 ready。
- 错误 DLC 不更新命令。
- 目标地址不匹配不更新命令。

### 阶段 3：电机命令块接入

目标：把两个 16 字节电机块转换为 A/B 两路 BLDC 命令。

计划：

- 定义 `Motor_Cmd_Block`。
- 在应用层实现 `APP_Board_ApplyMotorCommand()`.
- Motor1 映射到 BLDC A，Motor2 映射到 BLDC B；如果实车相反，用板级配置调整。
- `Mode=1` 时调用 `BSP_BLDC_6Step_SetMotorA/B()`。
- `Mode=0` 时调用 stop。
- `Mode=3` 或急停 flag 调用 estop。

验证：

- 主控只发 Motor1，只有 A 路动作。
- 主控只发 Motor2，只有 B 路动作。
- duty 为 0 时软停止。
- 方向 bit 改变时先软停止再换向。

### 阶段 4：舵机命令接入正式调度

目标：保留已验证舵机块，把它纳入 CAN 主流程。

计划：

- 根据当前板配置写入舵机 ID。
- 主循环周期性调用 `BSP_Servo_Sync_Write_2()`。
- 避免每次 CAN 中断都阻塞发送舵机命令。
- 舵机发送周期待确认，建议先保守。

验证：

- CAN 下发目标后两个舵机能按预期动作。
- 电机命令和舵机命令同帧下发时互不阻塞 TIM6。

### 阶段 5：状态反馈

目标：主控能看到驱动板当前状态。

计划：

- 组装 `g_Latest_TX_Data`。
- BLDC 状态来自 `BSP_BLDC_6Step_GetStatusA/B()`。
- 舵机状态来自 DMA 回包缓存。
- 周期发送 `APP_CAN_CMD_REALTIME_FB`。
- 收到 `APP_CAN_CMD_STATUS_QUERY` 时立即反馈一次。

验证：

- 主控能区分前板/后板。
- 主控能读到两个电机的 state、direction、duty、step period。
- 主控能读到两个舵机的实际回包或待确认占位。

### 阶段 6：通信安全闭环

目标：失联和错误帧不会让电机继续危险运行。

计划：

- 增加有效命令接收时间戳。
- 超时调用 `BSP_BLDC_6Step_CanTimeoutStop()`。
- 增加错误码和状态位。
- 对校验失败、未知命令、地址不匹配分别计数。

验证：

- 拔掉 CAN 或停止发送后，电机在超时时间内停机。
- 恢复通信后，需要明确命令才能重新运行。

### 阶段 7：双板镜像联调

目标：前后板用同一套源码，通过节点配置实现镜像控制。

计划：

- 确认前板 node id 为 `0x01`，后板 node id 为 `0x02`。
- 确认前后板电机 A/B 与实际左右/前后轮关系。
- 确认前后板舵机 ID 和镜像方向。
- 用广播帧测试同时停机。
- 用单播帧测试只控制前板或后板。

验证：

- 前板单播只动前板。
- 后板单播只动后板。
- 广播急停两板都停。
- 前进命令下前后轮方向一致，若不一致只调整板级方向配置。

## 建议优先改动文件

后续真正改源码时，建议顺序如下：

1. `Core/Inc/BSP_Robot_types.h`：协议结构体和大小检查。
2. `Core/Inc/BSP_fdcan.h`、`Core/Src/BSP_fdcan.c`：FDCAN 收发边界、ID 解码辅助、RX ready。
3. `Core/Inc/APP_Data.h`、`Core/Src/APP_Data.c`：主循环通信任务、命令应用、反馈组包。
4. `Core/Src/main.c`：已移除临时前驱测试；下一阶段将现有命令任务替换为正式 APP 任务循环。
5. `docs/COMMUNICATION_PROTOCOL.md`：补充实际协议布局和版本。

暂不建议优先改：

- `BSP_bldc_6step.*`：当前作为执行器接口基本够用。
- `BSP_servo.*`：当前已能动作，先不要扰动。
- `.ioc`、`tim.c`、`gpio.c`：除非确认要调整 FDCAN 位时序或硬件配置。

## 待确认清单

- 当前主控端是否已经按现有 `BSP_Servo_Cmd_t` 发送舵机块：待确认。
- 下行帧舵机区域最终是 8 字节、20 字节，还是沿用当前源码结构：待确认。
- 前板映射已确认：Motor1→A→左前，Motor2→B→右前，原始正转对应车辆前进。
- 后板映射已确认：Motor1→A→右后，Motor2→B→左后，原始反转对应车辆前进。
- 前后板硬件完全相同，后板采用镜像放置；镜像方向应由板级配置吸收。
- 通信超时时间：待确认。
- 舵机 CAN 命令刷新周期：待确认。
- FDCAN 仲裁段 1 Mbps、数据段 4 Mbps 是否需要按协议原文修正当前 `.ioc` 和 `fdcan.c`：待确认。
- 上电后舵机默认姿态：待确认。
- 状态反馈周期：待确认。

