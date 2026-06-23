# Program-wheel-leg-dog 固件工程

这是当前轮腿机器人底层 STM32 固件工程。当前维护主线是“FDCAN 执行层 + 前后板配置 + BLDC 开环六步换相 + 串行舵机同步写”。

## 当前基线

- 前板、后板和广播控制已完成当前最低预期测试。
- 前/后板共享同一份源码，通过 Keil Target 中的 `APP_BOARD_ROLE` 区分。
- 当前版本不是闭环 FOC，不包含电流环、速度环、位置环、力矩环和 ROS2 联调。
- 未从工程、源码或用户确认的信息统一写“待确认”。

## 维护入口

优先阅读：

1. [执行层基线](docs/EXECUTION_LAYER_BASELINE.md)
2. [APP / BSP API 边界](docs/API_BOUNDARY_REFERENCE.md)
3. [前后驱动板映射确认记录](docs/BOARD_MAPPING_CONFIRMATION.md)
4. [构建与烧录](docs/BUILD_AND_FLASH.md)

按需阅读：

- [引脚映射](docs/PIN_MAPPING.md)
- [电机参数](docs/MOTOR_PARAMETERS.md)
- [归档文档](docs/archive/)

## 当前工程事实

| 项目 | 当前值 |
| --- | --- |
| MCU | `STM32G431RBTx` |
| CubeMX | 6.17 |
| Keil / MDK | Keil v5 |
| HAL Driver | STM32G4xx HAL Driver V1.2.6 |
| 当前外设 | ADC1、DMA、FDCAN1、TIM1、TIM6、TIM8、USART1、GPIO |
| 前板 Target | `Program-wheel-leg-dog-front`，`APP_BOARD_ROLE=1` |
| 后板 Target | `Program-wheel-leg-dog-rear`，`APP_BOARD_ROLE=2` |

## 维护约束

- 不通过复制工程或复制源码区分前后板。
- 不把历史 FOC/AS5600 代码当作当前执行层已验证能力。
- 不在 APP 层直接操作 TIM、GPIO、UART 方向或 FDCAN FIFO。
- 不在 BSP 层解释 CAN 业务、整车动作或板级镜像关系。
- 修改协议、板级映射、API 或构建方式后，同步更新对应文档。
