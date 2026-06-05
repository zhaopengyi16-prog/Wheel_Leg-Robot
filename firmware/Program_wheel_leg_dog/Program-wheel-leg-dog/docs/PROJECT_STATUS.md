# 工程状态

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

- `.ioc` 中 `MxCube.Version=6.17.0`。
- `.ioc` 中 `ProjectManager.FirmwarePackage=STM32Cube FW_G4 V1.6.2`。
- `.ioc` 中 `ProjectManager.TargetToolchain=MDK-ARM V5.32`。
- `.ioc` 中 `Mcu.UserName=STM32G431RBTx`，`Mcu.CPN=STM32G431RBT6`。
- `.uvprojx` 中目标器件为 `STM32G431RBTx`。
- `.uvprojx` 中 Keil Pack 为 `Keil.STM32G4xx_DFP.2.2.0`。
- `.uvprojx` 中 ARMCLANG 版本配置为 `V6.16`。
- `Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal.c` 中 HAL 驱动版本为 `V1.2.6`。
- 工程启用 `ADC1`、`DMA`、`FDCAN1`、`TIM1`、`USART1`。
- `TIM1` 配置为中心对齐 PWM，Period 为 `4249`，DeadTime 为 `60`，输出 CH1/CH1N、CH2/CH2N、CH3/CH3N。
- `ADC1` 配置了 3 个 regular channel，分别为 `ADC_CHANNEL_1`、`ADC_CHANNEL_2`、`ADC_CHANNEL_3`，外部触发为 `ADC_EXTERNALTRIG_T1_CC1`。
- `FDCAN1` 配置为 `FDCAN_FRAME_FD_BRS`，标称参数和数据段参数均为 Prescaler `5`、SyncJumpWidth `2`、TimeSeg1 `26`、TimeSeg2 `7`。
- `USART1` 配置为半双工单线模式，波特率 `1000000`，使用 DMA1 Channel1 RX 和 DMA1 Channel2 TX。
- `PC4`、`PC5` 被配置为开漏输出、上拉、高速，现有 `BSP_5600iic.c` 将其作为 AS5600 软件 I2C 的 SCL/SDA。

## 当前源码观察

- 已存在 `Core/Inc/BSP_foc_openloop.h` 和 `Core/Src/BSP_foc_openloop.c`。
- 已存在 `Core/Inc/BSP_5600iic.h` 和 `Core/Src/BSP_5600iic.c`。
- `BSP_foc_openloop.*` 中存在 SVPWM、Clarke/Park、反 Park、反 Clarke、电角度计算、TIM1 PWM 输出、六步输出相关函数。
- `BSP_foc_openloop.*` 中存在 `POLE_PAIRS`、`VBUS_VOLTAGE` 等参数写死值，这些值没有在本轮被用户确认，后续必须视为待确认。
- `BSP_5600iic.*` 中存在 `AS5600_Read_Raw_Angle_Soft()`，读取 AS5600 `0x0E` 角度寄存器并返回 12 位原始角度。
- 当前工作区存在未暂存修改：`Core/Src/main.c` 和 `MDK-ARM/.vscode/c_cpp_properties.json`。本轮未修改这些文件。

## 硬件原理图审查结果

- 从硬件原理图确认：最新原理图 PDF 为 `hardware/驱动工程/电机驱动板.pdf`，文件日期为 2026-04-22。
- 从硬件原理图确认：PDF 元数据来源为 Altium Designer，创建日期为 `2026/4/22`，共 2 页。
- 从硬件原理图确认：主要器件包括 `STM32G431RBT6`、两颗 `DRV8316CTQRGFRQ1`、`TCAN332DR`、`TPS54331DR`、`AMS1117-3.3`、`8MHz` 晶振。
- 从硬件原理图确认：接口包括 `motorA`、`motorB`、`CAN`、`IICA`、`IICB`、`XT60/12V_IN`。
- 从硬件原理图确认：A 路驱动链路使用 `MCU_TIM1_*` 网名，和当前 firmware 启用 TIM1 的方向一致。
- 从硬件原理图确认：B 路驱动链路使用 `MCU_TIM8_*` 网名；当前 firmware 工程未启用 TIM8。
- 从硬件原理图确认：`PC4/PC5` 对应 `Encoder_IIC_B_SCL/SDA`，与当前软件 I2C GPIO 位置一致，但当前源码未区分目标编码器是 A 还是 B。
- 从硬件原理图确认：`PA15/PB9` 对应 `Encoder_IIC_A_SCL/SDA`，当前 CubeMX/firmware 未启用这两个引脚。
- 从硬件原理图确认：`PB6` 同坐标侧显示为 `DATA_STS`；从 firmware 工程确认，`PB6` 当前配置为 USART1 半双工 TX。此处存在硬件/固件用途不一致，需待确认。

## 待确认

- 当前 `main.c` 未暂存改动是否保留：待确认。
- 当前 `.vscode/c_cpp_properties.json` 未暂存改动是否保留：待确认。
- 电机型号、极对数、相序、母线电压、空载测试电压：待确认。
- 驱动板硬件版本、DRV8316 使能逻辑和保护策略：待确认。
- AS5600 实际目标接口、供电电压、磁铁安装方向、角度方向：待确认。
- ADC1 三路采样的量程和标定关系：待确认。
- FDCAN 协议是否参与当前 FOC 阶段：待确认。
