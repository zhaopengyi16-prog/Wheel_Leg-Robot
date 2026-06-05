# Program-wheel-leg-dog 固件工程

这是当前轮腿机器人底层 STM32 固件工程。本文融合了 `firmware/README.md` 中的工程上下文和本工程 README 的具体信息，作为后续 Codex 进行小步 FOC 开发前的主要入口。

## 用户已确认

- 当前 STM32 工程位于 `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/`。
- STM32CubeMX 版本为 6.17。
- Keil / MDK 版本为 Keil v5。
- 当前工程不是六步换相工程。
- 当前工程目标是纯 FOC 方向开发。
- 后续目标是实现基于 AS5600 编码器角度反馈的电压模式有感 FOC。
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
- 当前启用外设包括 `ADC1`、`DMA`、`FDCAN1`、`TIM1`、`USART1`、`GPIO`、`RCC`、`SYS`。
- `Core/` 中已存在 `BSP_foc_openloop.*`、`BSP_5600iic.*`、`BSP_fdcan.*`、`BSP_servo.*` 和 `APP_Data.*`。

## 当前边界

- 文档中的“FOC”特指编码器有感电压模式 FOC。
- 当前不把项目描述为六步换相已验证工程。
- 当前阶段不做电流环、速度环、位置环、力矩环和 ROS2 联调。
- 未从工程文件或用户确认的信息统一写“待确认”。
- 后续代码开发必须小步进行，每一步都先说明目标、影响范围和验证方式。

## 当前源码观察

- `BSP_foc_openloop.*` 中含 SVPWM、Clarke/Park、反 Park、反 Clarke、电角度计算、TIM1 PWM 输出和六步输出相关函数。
- `BSP_foc_openloop.*` 中含六步输出、开环/测试命名和待确认参数，后续改造前必须先做基线确认。
- `BSP_foc_openloop.*` 中的 `POLE_PAIRS`、`VBUS_VOLTAGE` 等写死参数不能作为硬件事实，必须视为待确认。
- `BSP_5600iic.*` 提供 AS5600 软件 I2C 原始角度读取入口 `AS5600_Read_Raw_Angle_Soft()`，后续需要先单独验证读数。
- 当前工作区存在未暂存修改：`Core/Src/main.c` 和 `MDK-ARM/.vscode/c_cpp_properties.json`。融合 README 时未修改这些文件。

## 文档

- [工程状态](docs/PROJECT_STATUS.md)
- [引脚映射](docs/PIN_MAPPING.md)
- [FOC 开发计划](docs/FOC_PLAN.md)
- [AS5600 编码器](docs/ENCODER_AS5600.md)
- [电机参数](docs/MOTOR_PARAMETERS.md)
- [构建与烧录](docs/BUILD_AND_FLASH.md)

## 待确认

- 当前 `main.c` 未暂存改动是否保留：待确认。
- 当前 `.vscode/c_cpp_properties.json` 未暂存改动是否保留：待确认。
- 电机型号、极对数、相序、母线电压、空载安全测试电压：待确认。
- 驱动芯片完整型号、供电电压、保护策略、使能逻辑：待确认。
- AS5600 实际接线、供电电压、电平、磁铁安装方向和实际读数方向：待确认。
- ADC 三个通道对应的物理量和量程：待确认。
- CAN ID、协议用途、是否参与当前 FOC 阶段：待确认。
- Keil 编译、烧录和调试器实际步骤：待确认。
