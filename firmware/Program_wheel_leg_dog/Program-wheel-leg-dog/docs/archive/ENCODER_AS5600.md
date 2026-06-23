# AS5600 编码器

本文记录当前工程中 AS5600 相关的已确认事实和待确认项。

## 用户已确认

- 后续目标是实现基于 AS5600 编码器角度反馈的电压模式有感 FOC。
- 当前阶段主线为 A/B 双电机开环六步换相测试，尚未进入 AS5600 有感 FOC。

## 从工程文件和源码确认

- 工程未启用硬件 I2C 外设。
- `PC4`、`PC5` 在 `.ioc` 和 `gpio.c` 中配置为 GPIO 开漏输出、上拉、初始高电平。
- `Core/Src/BSP_5600iic.c` 将 `PC4` 定义为 SCL，将 `PC5` 定义为 SDA。
- `Core/Src/BSP_5600iic.c` 使用软件 I2C 访问 AS5600。
- AS5600 7 位地址在源码中为 `0x36`。
- 写地址为 `0x6C`，读地址为 `0x6D`。
- 角度寄存器首地址为 `0x0E`。
- `AS5600_Read_Raw_Angle_Soft()` 读取两个字节，并返回 `((msb << 8) | lsb) & 0x0FFF`。
- `Core/Inc/BSP_5600iic.h` 中定义 `AS5600_RESOLUTION 4096.0f`。
- 读取失败时当前实现返回 `0xFFFF`。
- 当前 `BSP_bldc_6step.*` 不读取 AS5600；TIM6 换相 Tick 路径不执行软件 I2C。
- 当前 APP 通过 CAN 下行结构中的开环 duty、方向和 `step_period_ms` 控制 BLDC，不使用 AS5600 实际速度或角度反馈。

## 从硬件原理图确认

- 最新原理图 PDF 为 `hardware/驱动工程/电机驱动板.pdf`，文件日期为 2026-04-22。
- 原理图中存在 `IICA`、`IICB` 两个 4Pin 编码器接口。
- `IICB` 对应 `Encoder_IIC_B_SCL` 和 `Encoder_IIC_B_SDA`。
- `Encoder_IIC_B_SCL` 映射到 `PC4`，`Encoder_IIC_B_SDA` 映射到 `PC5`。
- `IICB` 与当前软件 I2C 源码使用的 `PC4/PC5` 一致，但当前源码未区分目标是 A 编码器还是 B 编码器。
- `IICA` 对应 `Encoder_IIC_A_SCL` 和 `Encoder_IIC_A_SDA`。
- `Encoder_IIC_A_SCL` 映射到 `PA15`，`Encoder_IIC_A_SDA` 映射到 `PB9`。
- 当前 CubeMX/firmware 未启用 `PA15/PB9`，因此 `IICA` 不能作为当前 AS5600 代码的默认路径。

## 后续最小验证

- 先验证静止时原始角度是否稳定。
- 再手动缓慢转动电机，记录原始角度是否连续变化。
- 再确认跨零位置 `4095/0` 附近是否正常。
- 最后确认机械正方向对应原始角度递增还是递减。
- AS5600 验证应放在主循环低频任务或独立调试流程中，不应放入 TIM6 六步换相中断。

## 待确认

- AS5600 实际供电电压：待确认。
- AS5600 与 STM32 的电平兼容性：待确认。
- SCL/SDA 外部上拉电阻是否存在及阻值：待确认。
- 磁铁安装方向、距离、同轴度：待确认。
- 编码器机械零点和电角度零点关系：待确认。
- 当前软件 I2C 延时在实际硬件上的可靠频率：待确认。
- 当前 FOC 阶段目标编码器接口是 `IICA` 还是 `IICB`：待确认。
