# 工程状态

## 用户已确认

前后板映射的确认过程、证据等级和软件约束见 [前后驱动板映射确认记录](BOARD_MAPPING_CONFIRMATION.md)。

- 当前 STM32 工程位于 `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/`。
- STM32CubeMX 版本为 6.17。
- Keil / MDK 版本为 Keil v5。
- 当前新方向：用户已更新 `.ioc`，计划采用六步换相方式进行全局驱动。
- 当前 CubeMX 意图：TIM1/TIM8 均采用 `3PWM + 3GPIO` 方式服务六步换相。
- 用户确认：DRV8316 当前硬件模式为 `6PWM`，且硬件层面已验证可行。
- 用户反馈：Keil 工程当前可以正常编译。
- 用户反馈：当前六步换相测试中电机可正常运转；受测试条件限制，目前仅前部两个电机具备驱动测试条件。
- 用户确认：前后驱动板硬件完全相同，后板相对前板镜像放置。
- 用户确认：前板 BLDC A=左前、B=右前，A/B 正转前进、反转后退；后板 BLDC A=右后、B=左后，A/B 正转后退、反转前进。
- 用户确认：舵机 ID01=左前、ID02=右前、ID03=右后、ID04=左后。
- 历史目标曾记录为基于 AS5600 编码器角度反馈的电压模式有感 FOC；当前以六步换相定时器审查作为新基线。
- 当前阶段不包含电流环、速度环、位置环、力矩环和 ROS2 联调。
- 当前不允许猜测硬件参数。

## 从工程文件确认

- `.ioc` 中 `MxCube.Version=6.17.0`。
- `.ioc` 中 `ProjectManager.FirmwarePackage=STM32Cube FW_G4 V1.6.2`。
- `.ioc` 中 `ProjectManager.TargetToolchain=MDK-ARM V5.32`。
- `.ioc` 中 `Mcu.UserName=STM32G431RBTx`，`Mcu.CPN=STM32G431RBT6`。
- `.uvprojx` 中目标器件为 `STM32G431RBTx`。
- `.uvprojx` 中 Keil Pack 为 `Keil.STM32G4xx_DFP.2.2.0`。
- `.uvprojx` 中 ARMCLANG 版本配置为 `V6.16`。
- `Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal.c` 中 HAL 驱动版本为 `V1.2.6`。
- 工程启用 `ADC1`、`DMA`、`FDCAN1`、`TIM1`、`TIM6`、`TIM8`、`USART1`。
- `TIM1` 配置为中心对齐 PWM，Period 为 `4249`，RepetitionCounter 为 `1`，输出 CH1/CH2/CH3；PB13/PB14/PB15 当前为 GPIO 输出。
- `TIM8` 配置为中心对齐 PWM，Period 为 `4249`，RepetitionCounter 为 `1`，输出 CH1/CH2/CH3；PA7/PB0/PB1 当前为 GPIO 输出。
- `TIM1`/`TIM8` DeadTime 当前生成代码均为 `0`。
- 按 APB2 timer clock `170 MHz`、ARR `4249`、中心对齐推导，TIM1/TIM8 PWM 频率约为 `20 kHz`。
- TIM6 当前作为 BLDC 六步换相基础调度定时器，1ms 中断只提供基础节拍；A/B 两路具体换相步进由各自 `step_period_ms` 周期计数决定。
- `ADC1` 配置了 3 个 regular channel，分别为 `ADC_CHANNEL_1`、`ADC_CHANNEL_2`、`ADC_CHANNEL_3`，外部触发为 `ADC_EXTERNALTRIG_T1_CC1`。
- `FDCAN1` 配置为 `FDCAN_FRAME_FD_BRS`，标称参数和数据段参数均为 Prescaler `5`、SyncJumpWidth `2`、TimeSeg1 `26`、TimeSeg2 `7`。
- `USART1` 配置为半双工单线模式，波特率 `1000000`，使用 DMA1 Channel1 RX 和 DMA1 Channel2 TX。
- `PC4`、`PC5` 被配置为开漏输出、上拉、高速，现有 `BSP_5600iic.c` 将其作为 AS5600 软件 I2C 的 SCL/SDA。

## 当前源码观察

- 已存在 `Core/Inc/BSP_foc_openloop.h` 和 `Core/Src/BSP_foc_openloop.c`。
- 已存在 `Core/Inc/BSP_5600iic.h` 和 `Core/Src/BSP_5600iic.c`。
- `BSP_foc_openloop.*` 中存在 SVPWM、Clarke/Park、反 Park、反 Clarke、电角度计算、TIM1 PWM 输出、六步输出相关函数。
- `BSP_foc_openloop.*` 当前六步输出仍操作 TIM1 `CCxE/CCxNE`，与新的 TIM1 N 侧 GPIO 配置不匹配。
- `BSP_FOC_TIM1_Init()` 当前仍调用 TIM1 互补 PWMN 启动函数，和“3PWM+3GPIO”意图不一致。
- 当前主流程已使用 `BSP_BLDC_6Step_Init()` 替代旧 `BSP_FOC_TIM1_Init()`。
- `BSP_BLDC_6Step_Init()` 只负责启动 TIM1/TIM8 三路主 PWM、初始化 GPIO 输出和内部状态，默认 A/B 全关断；TIM6 由 `main.c` 在 BSP 初始化后调用 `HAL_TIM_Base_Start_IT(&htim6)` 启动。
- 当前已新增 `BSP_bldc_6step.*`，A 路使用 TIM1 + PB13/PB14/PB15，B 路使用 TIM8 + PA7/PB0/PB1；A 路换相表已按用户单独验证结果保留，B 路相序仍待实测确认。
- 工程中当前唯一的 `HAL_TIM_PeriodElapsedCallback()` 位于 `stm32g4xx_it.c`，当中断来源为 TIM6 时调用 `BSP_BLDC_6Step_Task_1ms()`。
- `BSP_BLDC_6Step_SetMotorA/B(duty, step_period_ms, dir)` 可更新各自开环 duty、换相步间隔和目标方向；该接口不是电流环、速度环或力矩环。
- `BSP_bldc_6step.*` 当前提供 A/B 独立启动、独立停止、独立 duty、独立换相周期、正反转、软启动、软停止、全局急停锁存、急停解除、状态查询和 CAN 超时停机预留接口。
- `APP_Dance.*`、`APP_Jump.*` 以及 `APP_Data.c` 内的动作演示和测试序列已删除。
- 新增 `APP_BoardConfig.*`，默认前板配置；后板通过编译宏选择。节点 ID、舵机 ID、Motor1/2 通道和镜像方向修正已集中配置。
- `BSP_fdcan.*` 当前按目标节点 ID 做硬件过滤：接收本板 ID 与广播 ID；ISR 只缓存 64 字节原始帧，不再直接写 `g_Latest_RX_Data`。
- `APP_CanProtocol.h` 当前集中定义 29-bit ID 布局、节点 ID、命令字和优先级；`BSP_fdcan.h` 不再保存协议宏。
- `APP_Data.c` 当前通过 `APP_CAN_ProcessRx_Task()` 从 BSP 原始缓存取帧，只有合法 `APP_CAN_CMD_ACTION_EXECUTE` 才提交为新的执行器命令。
- `main.c` 当前调用 `APP_Board_Data_Init()`，主循环依次调用 `APP_CAN_ProcessRx_Task()`、`Board_Main_Cmd_Task()` 和 `Board_Data_Recall_Task()`。
- `Board_Main_Cmd_Task()` 当前只在 APP 层提交新命令后下发 BLDC 和舵机，避免主循环重复刷写同一帧命令。
- `BSP_servo.*` 当前已移除对 `g_Latest_TX_Data` 和 `BSP_fdcan.h` 的历史依赖；舵机反馈目标 ID 由 `main.c` 根据 `APP_BoardConfig` 配置，前板为 ID01/ID02，后板为 ID03/ID04。
- CAN 超时停机策略暂时只预留时间戳和常量，未启用自动停机。
- `fdcan.c` 中 `ExtFiltersNbr` 已从 `1` 调整为 `2`，用于同时配置本板 ID 与广播 ID 扩展过滤器；`.ioc` 后续需同步确认。
- 当前环境未发现 Keil/ArmClang 命令行工具；源码静态检查通过，实际 Keil 编译结果待本机验证。
- `BSP_foc_openloop.*` 中存在 `POLE_PAIRS`、`VBUS_VOLTAGE` 等参数写死值，这些值没有在本轮被用户确认，后续必须视为待确认。
- `BSP_5600iic.*` 中存在 `AS5600_Read_Raw_Angle_Soft()`，读取 AS5600 `0x0E` 角度寄存器并返回 12 位原始角度。
- 当前工作区存在多处未暂存修改，包含 CubeMX 生成文件、六步换相业务代码和文档更新；修改前需继续避免覆盖用户未说明的改动。

## 硬件原理图审查结果

- 从硬件原理图确认：最新原理图 PDF 为 `hardware/驱动工程/电机驱动板.pdf`，文件日期为 2026-04-22。
- 从硬件原理图确认：PDF 元数据来源为 Altium Designer，创建日期为 `2026/4/22`，共 2 页。
- 从硬件原理图确认：主要器件包括 `STM32G431RBT6`、两颗 `DRV8316CTQRGFRQ1`、`TCAN332DR`、`TPS54331DR`、`AMS1117-3.3`、`8MHz` 晶振。
- 从硬件原理图确认：接口包括 `motorA`、`motorB`、`CAN`、`IICA`、`IICB`、`XT60/12V_IN`。
- 从硬件原理图确认：A 路驱动链路使用 `MCU_TIM1_*` 网名，和当前 firmware 启用 TIM1 的方向一致。
- 从硬件原理图确认：B 路驱动链路使用 `MCU_TIM8_*` 网名；当前 `.ioc` 已启用 TIM8 CH1/CH2/CH3，当前 BLDC 六步模块会启动 TIM8 CH1/CH2/CH3 主 PWM。
- 从硬件原理图确认：`PC4/PC5` 对应 `Encoder_IIC_B_SCL/SDA`，与当前软件 I2C GPIO 位置一致，但当前源码未区分目标编码器是 A 还是 B。
- 从硬件原理图确认：`PA15/PB9` 对应 `Encoder_IIC_A_SCL/SDA`，当前 CubeMX/firmware 未启用这两个引脚。
- 从硬件原理图确认：`PB6` 同坐标侧显示为 `DATA_STS`；从 firmware 工程确认，`PB6` 当前配置为 USART1 半双工 TX。此处存在硬件/固件用途不一致，需待确认。

## 待确认

- 当前 `main.c` 未暂存改动是否保留：待确认。
- 当前 `.vscode/c_cpp_properties.json` 未暂存改动是否保留：待确认。
- 电机型号、极对数、相序、母线电压、空载测试电压：待确认。
- DRV8316 MODE/RMODE 或 SPI 配置、A/B 两路 `INHx/INLx` 与 MCU 引脚逐项对应关系：待确认。
- 驱动板硬件版本、DRV8316 使能逻辑和保护策略：待确认。
- 舵机机械安全范围以及现有动作源码所表达的上下方向实机验证：待确认。
- AS5600 实际目标接口、供电电压、磁铁安装方向、角度方向：待确认。
- ADC1 三路采样的量程和标定关系：待确认。
- FDCAN 协议是否参与当前 FOC 阶段：待确认。
