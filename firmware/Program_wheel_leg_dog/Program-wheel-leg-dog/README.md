# Program-wheel-leg-dog 固件工程

这是当前轮腿机器人底层 STM32 固件工程。本文融合了 `firmware/README.md` 中的工程上下文和本工程 README 的具体信息，作为后续 Codex 进行小步 FOC 开发前的主要入口。

## 用户已确认

- 当前 STM32 工程位于 `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/`。
- STM32CubeMX 版本为 6.17。
- Keil / MDK 版本为 Keil v5。
- 当前新方向：用户已更新 `.ioc`，计划采用六步换相方式进行全局驱动。
- 当前 CubeMX 意图：TIM1/TIM8 均采用 `3PWM + 3GPIO` 方式服务六步换相。
- 用户确认：DRV8316 当前硬件模式为 `6PWM`，且硬件层面已验证可行。
- 用户反馈：当前六步换相测试中电机可正常运转；受测试条件限制，目前仅前部两个电机具备驱动测试条件。
- 历史目标曾记录为基于 AS5600 编码器角度反馈的电压模式有感 FOC；当前文档以本轮六步换相审查为新基线。
- 当前阶段不包含电流环、速度环、位置环、力矩环和 ROS2 联调。
- 当前不允许猜测硬件参数。

## 从工程文件确认

- CubeMX 配置文件：`Program-wheel-leg-dog.ioc`。
- CubeMX 工程标记：`.mxproject`。
- Keil 工程文件：`MDK-ARM/Program-wheel-leg-dog.uvprojx`。
- Keil 工程目标：`Program-wheel-leg-dog`。
- 输出目录：`MDK-ARM/Program-wheel-leg-dog/`。
- 目标 MCU：`STM32G431RBTx`，`.ioc` 中 CPN 为 `STM32G431RBT6`，封装为 `LQFP64`。
- STM32Cube 固件包：`STM32Cube FW_G4 V1.6.2`。
- HAL 驱动版本：`STM32G4xx HAL Driver V1.2.6`。
- Keil DFP Pack：`Keil.STM32G4xx_DFP.2.2.0`。
- ARM 编译器配置：工程文件中为 ARMCLANG `V6.16`。
- 当前启用外设包括 `ADC1`、`DMA`、`FDCAN1`、`TIM1`、`TIM6`、`TIM8`、`USART1`、`GPIO`、`RCC`、`SYS`。
- TIM1 当前为 PA8/PA9/PA10 三路 PWM，PB13/PB14/PB15 为 GPIO 输出，意图对应 A 路 `3PWM + 3GPIO`。
- TIM8 当前为 PC6/PC7/PC8 三路 PWM，PA7/PB0/PB1 为 GPIO 输出，意图对应 B 路 `3PWM + 3GPIO`。
- 按 170 MHz timer clock、ARR `4249`、中心对齐推导，TIM1/TIM8 PWM 频率约为 `20 kHz`。
- TIM6 当前为 BLDC 六步换相基础调度定时器，`Prescaler=169`、`Period=999`，按 170 MHz timer clock 推导为 `1 ms` update 周期；具体换相步进由 A/B 两路各自的 `step_period_ms` 计数决定。
- `Core/` 中已存在 `BSP_bldc_6step.*`、`BSP_foc_openloop.*`、`BSP_5600iic.*`、`BSP_fdcan.*`、`BSP_servo.*` 和 `APP_Data.*`。

## 当前边界

- 当前文档中的“六步换相”指开环六步换相测试链路，不等同于固件闭环驱动、四电机全局驱动或整车控制已完成验证。
- 当前用户已确认 DRV8316 硬件 `6PWM` 模式可行；固件侧 `3PWM + 3GPIO` A/B 双电机开环六步模块已接入并可用于前部两电机测试。
- TIM6 `1 ms` 只作为基础调度节拍，当前 A/B 两路可通过独立换相周期计数做开环速度粗调，但不承诺中高速性能。
- A 路 TIM1 换相表由用户单独验证成功；B 路 TIM8 相序仍待实测确认。
- 当前 A/B 与整车左/右或前轮实际位置的对应关系仍待实车接线确认。
- 当前阶段不做电流环、速度环、位置环、力矩环和 ROS2 联调。
- 未从工程文件或用户确认的信息统一写“待确认”。
- 后续代码开发必须小步进行，每一步都先说明目标、影响范围和验证方式。

## 当前源码观察

- `BSP_foc_openloop.*` 中含 SVPWM、Clarke/Park、反 Park、反 Clarke、电角度计算、TIM1 PWM 输出和六步输出相关函数。
- `BSP_foc_openloop.*` 中的六步输出仍使用 TIM1 `CCxE/CCxNE` 宏控制相使能；当前 PB13/PB14/PB15 已是 GPIO，因此这部分和新的 `3PWM + 3GPIO` 配置不匹配。
- 当前主流程已使用 `BSP_BLDC_6Step_Init()` 替代旧 `BSP_FOC_TIM1_Init()`。
- A 路已接入用户验证过的 TIM1 六步换相表：TIM1 CCR1/2/3 对应 U/V/W 上桥 PWM，PB13/PB14/PB15 对应 U/V/W 下桥 GPIO。
- B 路已新增 TIM8 六步换相表：TIM8 CCR1/2/3 对应 U/V/W 上桥 PWM，PA7/PB0/PB1 对应 U/V/W 下桥 GPIO；相序仍待实测。
- TIM6 中断通过唯一的 `HAL_TIM_PeriodElapsedCallback()` 调用轻量级 `BSP_BLDC_6Step_Task_1ms()`，任务内按 A/B 各自的 `step_period_ms` 累计到期后再推进换相步。
- `BSP_BLDC_6Step_Init()` 负责 PWM/GPIO 和内部状态初始化，默认 A/B 全关断；TIM6 中断启动由 `main.c` 中的 `HAL_TIM_Base_Start_IT(&htim6)` 负责。
- `BSP_BLDC_6Step_SetMotorA/B(duty, step_period_ms, dir)` 可在运行中更新开环 duty、每步换相间隔和目标方向；运行中收到反方向命令时先软停止，再切换方向并重新软启动。
- `BSP_bldc_6step.*` 当前提供 A/B 独立启动、独立停止、独立 duty、独立换相周期、正反转、软启动、软停止、全局急停锁存、急停解除、状态查询和 CAN 超时停机预留接口。
- 当前方向枚举为 `BLDC_DIR_FORWARD` 和 `BLDC_DIR_REVERSE`；急停相关接口为 `BSP_BLDC_6Step_EStop()` 和 `BSP_BLDC_6Step_ClearEStop()`。
- 当前 `main.c` 主循环中存在临时前驱测试代码：前进数秒、后退数秒，再通过 A/B 差速进行转向；测试参数为 `duty=2500U`、`step_period_ms=5U`。
- 当前前驱测试代码仅用于上板验证，不是正式运动控制入口，也不是 CAN、舵机或 AS5600 控制链路。
- 旧 `BSP_FOC_TIM1_Init()` 仍保留在源码中作为历史 FOC/测试入口，但当前主流程不再调用。
- `BSP_foc_openloop.*` 中的 `POLE_PAIRS`、`VBUS_VOLTAGE` 等写死参数不能作为硬件事实，必须视为待确认。
- `BSP_5600iic.*` 提供 AS5600 软件 I2C 原始角度读取入口 `AS5600_Read_Raw_Angle_Soft()`，后续需要先单独验证读数。
- 当前工作区存在多处未暂存修改，包含 CubeMX 生成文件、BLDC 六步换相源码、主流程测试代码和文档；修改前必须继续避免覆盖用户未说明的改动。

## 文档

- [工程状态](docs/PROJECT_STATUS.md)
- [引脚映射](docs/PIN_MAPPING.md)
- [FOC 开发计划](docs/FOC_PLAN.md)
- [TIM1/TIM8 六步换相定时器审查](docs/TIMER_6STEP_REVIEW.md)
- [AS5600 编码器](docs/ENCODER_AS5600.md)
- [电机参数](docs/MOTOR_PARAMETERS.md)
- [构建与烧录](docs/BUILD_AND_FLASH.md)

## 待确认

- 当前 `main.c` 未暂存改动是否保留：待确认。
- 当前 `.vscode/c_cpp_properties.json` 未暂存改动是否保留：待确认。
- 电机型号、极对数、相序、母线电压、空载安全测试电压：待确认。
- DRV8316 MODE/RMODE 或 SPI 配置、A/B 两路 `INHx/INLx` 与 MCU 引脚逐项对应关系：待确认。
- B 路 TIM8 相序、低侧 GPIO 有效电平、最大安全 duty、母线电压：待确认。
- 当前前驱测试中 A/B 对应车辆左/右或前轮实际位置：待确认。
- `.ioc` 中 `ProjectManager.functionlistsort` 仍残留 `MX_TIM2_Init-TIM2`，源码已切换为 TIM6，后续需在 CubeMX 中复核生成顺序：待确认。
- 驱动芯片完整型号、供电电压、保护策略、使能逻辑：待确认。
- AS5600 实际接线、供电电压、电平、磁铁安装方向和实际读数方向：待确认。
- ADC 三个通道对应的物理量和量程：待确认。
- CAN ID、协议用途、是否参与当前 FOC 阶段：待确认。
- Keil 编译、烧录和调试器实际步骤：待确认。
