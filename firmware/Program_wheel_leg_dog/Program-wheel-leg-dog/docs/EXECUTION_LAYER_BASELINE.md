# 执行层基线

本文是当前 firmware 的维护入口，用于说明“这个版本能做什么、主流程怎么走、哪些边界不能混用”。过程性分析已归档到 `archive/`。

## 当前目标

- 主控通过 FDCAN 控制前/后两块执行板。
- 每块执行板控制 2 路 BLDC 开环六步换相电机和 2 个串行舵机。
- 前板、后板和广播控制已完成最低预期实机测试。
- 当前版本作为执行层基线，不代表闭环 FOC、整车高级状态机或完整保护策略已经完成。

## 已确认

| 项目 | 当前结论 |
| --- | --- |
| MCU | STM32G431RBTx |
| CubeMX | 6.17 |
| Keil / MDK | Keil v5 |
| HAL | STM32G4xx HAL Driver V1.2.6 |
| 驱动模式 | DRV8316 硬件 `6PWM`，firmware 当前按 `3PWM + 3GPIO` 六步换相输出 |
| 前板 Target | `Program-wheel-leg-dog-front`，`APP_BOARD_ROLE=1` |
| 后板 Target | `Program-wheel-leg-dog-rear`，`APP_BOARD_ROLE=2` |
| 前板 CAN 节点 | `0x01` |
| 后板 CAN 节点 | `0x02` |
| 广播节点 | `0xFF` |

## 主流程

初始化顺序：

```text
MX_*_Init()
-> APP_Board_Data_Init()
-> User_FDCAN_Init()
-> BSP_Servo_Set_Status_Targets()
-> BSP_Servo_Start_DMA_Rx_Init()
-> BSP_BLDC_6Step_Init()
-> HAL_TIM_Base_Start_IT(TIM6)
```

主循环任务：

```text
APP_CAN_ProcessRx_Task()
-> Board_Main_Cmd_Task()
-> Board_Data_Recall_Task()
```

中断边界：

```text
FDCAN RX FIFO0 -> BSP 原始帧缓存
TIM6 1 ms      -> BSP_BLDC_6Step_Task_1ms()
USART1 DMA     -> 舵机回包缓存
```

## APP 层职责

| 文件 | 职责 |
| --- | --- |
| `APP_CanProtocol.h` | 29-bit CAN ID 位段、节点 ID、命令字和优先级定义 |
| `APP_BoardConfig.*` | 前/后板角色、节点 ID、舵机 ID、Motor1/2 到 BLDC A/B 的映射和方向修正 |
| `APP_Data.*` | 接收帧提交、命令缓存、执行器分发和反馈任务占位 |

APP 层可以解释协议和板级角色，但不直接操作 TIM、GPIO、UART 方向或 FDCAN FIFO。

## BSP 层职责

| 文件 | 职责 |
| --- | --- |
| `BSP_fdcan.*` | FDCAN 初始化、目标过滤、64 字节原始帧缓存和发送 |
| `BSP_servo.*` | USART1 半双工舵机同步写、DMA 接收和舵机反馈缓存 |
| `BSP_bldc_6step.*` | A/B 两路开环六步换相、软启停、急停锁存和 1 ms 调度 |
| `BSP_5600iic.*` | AS5600 软件 I2C 读取入口，当前非主线 |
| `BSP_foc_openloop.*` | 历史 FOC/测试代码，当前主流程不调用 |

BSP 层只负责外设和执行器，不解释整车动作和 CAN 业务语义。

## 当前执行语义

- FDCAN 只接收本板目标 ID 和广播 ID。
- 中断只缓存原始帧，不直接驱动电机或舵机。
- `APP_CAN_ProcessRx_Task()` 只提交 `APP_CAN_CMD_ACTION_EXECUTE`。
- `Board_Main_Cmd_Task()` 只在有新命令时下发执行器，避免主循环重复刷写同一帧。
- 舵机 ID 由 `APP_BoardConfig` 根据前/后板角色覆盖，不依赖主控帧内固定 ID。
- 后板通过板级方向修正吸收镜像安装差异，主控仍使用车辆级方向语义。

## 当前测试基线

| 目标 | 扩展帧 ID |
| --- | --- |
| 前板 | `0x04002000` |
| 后板 | `0x04004000` |
| 广播 | `0x041FE000` |

当前测试中，BLDC duty 建议不低于 `2200`。该值是当前测试经验，不代表最大安全 duty 或长期运行边界。

## 当前未封存

- CRC 校验。
- 通信超时自动停机。
- 状态反馈组包和上行周期。
- 舵机机械安全范围和实际上下方向。
- 电机型号、极对数、母线电压、安全限流和最大 duty。
- DRV8316 输入逐项对应、有效电平和硬件保护链路。
- AS5600、ADC 与 FOC 闭环链路。
- `.ioc` 中 `FDCAN1.ExtFiltersNbr=1` 尚未同步到源码当前使用的 `2`。

## 维护入口

- API 边界见 [API_BOUNDARY_REFERENCE.md](API_BOUNDARY_REFERENCE.md)。
- 前后板映射见 [BOARD_MAPPING_CONFIRMATION.md](BOARD_MAPPING_CONFIRMATION.md)。
- 引脚和外设见 [PIN_MAPPING.md](PIN_MAPPING.md)。
- 构建烧录见 [BUILD_AND_FLASH.md](BUILD_AND_FLASH.md)。
- 电机和安全参数见 [MOTOR_PARAMETERS.md](MOTOR_PARAMETERS.md)。
