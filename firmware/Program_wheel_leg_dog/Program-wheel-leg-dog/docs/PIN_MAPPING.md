# 引脚映射

本文只记录从 firmware 工程、当前源码和硬件原理图确认的信息。无法确认的功能含义、实际接线和实验结论统一写“待确认”。

本文同时作为板级接线确认表使用。表中的“已确认”只表示工程文件与原理图能够互相对应；涉及线束、装配位置、电机方向和实机有效电平时，仍必须通过实物检查或受控点动确认。

前后板整车映射的确认过程和依据见 [前后驱动板映射确认记录](BOARD_MAPPING_CONFIRMATION.md)。

## 板级功能总表

| 板级功能 | MCU 资源 | 板上/接口信号 | 当前软件模块 | 实机状态 |
| --- | --- | --- | --- | --- |
| 电机 A 三路高侧控制 | TIM1 CH1/2/3：PA8/PA9/PA10 | `MCU_TIM1_CH1/2/3_OUT` | `BSP_bldc_6step.*` | A 路换相表已由用户测试可转；前/后板轮位和方向已确认 |
| 电机 A 三路低侧控制 | GPIO：PB13/PB14/PB15 | `MCU_TIM1_CH1N/2N/3N_OUT` | `BSP_bldc_6step.*` | DRV8316 输入逐项关系待确认 |
| 电机 B 三路高侧控制 | TIM8 CH1/2/3：PC6/PC7/PC8 | `MCU_TIM8_CH1/2/3_OUT` | `BSP_bldc_6step.*` | 前/后板轮位和方向已确认 |
| 电机 B 三路低侧控制 | GPIO：PA7/PB0/PB1 | `MCU_TIM8_CH1N/2N/3N_OUT` | `BSP_bldc_6step.*` | DRV8316 输入逐项关系待确认 |
| 驱动 A/B 唤醒 | GPIO：PA3/PA4 | `A_SLEEP` / `B_SLEEP` | `BSP_bldc_6step.*` | 有效电平和安全上电时序待确认 |
| CAN 总线 | FDCAN1：PA11/PA12 | CAN 接口，经 TCAN332 | `BSP_fdcan.*` | MCU/原理图映射已确认；物理接口边界不纳入当前软件整理范围 |
| 串行舵机总线 | USART1_TX：PB6 | 原理图网名 `DATA_STS` | `BSP_servo.*` | 固件可驱动舵机；接口针序、供电和反馈语义待确认 |
| 编码器 B | 软件 I2C：PC4/PC5 | `Encoder_IIC_B_SCL/SDA`、IICB | `BSP_5600iic.*` | 原理图映射已确认；实际安装和读数方向待确认 |
| 编码器 A | PA15/PB9 | `Encoder_IIC_A_SCL/SDA`、IICA | 当前未接入 | CubeMX 未启用，待确认 |
| 三路模拟采样 | ADC1：PA0/PA1/PA2 | `A_SOA/SOB/SOC_OUT` | 当前无正式 BSP | 物理量、量程、标定和保护用途待确认 |
| 调试烧录 | SWD：PA13/PA14 | `SWD` / `SWC` | Keil/ST-LINK 待确认 | 物理接口边界不纳入当前软件整理范围 |

## 前后驱动板逻辑映射

前、后驱动板复用同一份源码，通过板级配置区分。下表中的整车安装与方向关系由用户确认，不能仅从 MCU 引脚推导。

| 配置项 | 前板 | 后板 | 当前状态 |
| --- | --- | --- | --- |
| CAN 节点 ID | `0x01` | `0x02` | 前/后板 Keil Target 已建立，分别通过 `APP_BOARD_ROLE=1/2` 区分 |
| 板在整车中的安装方式 | 正向安装 | 相对前板镜像安装 | 用户已确认，硬件完全相同 |
| 舵机 1/2 ID | ID01 左前 / ID02 右前 | ID03 右后 / ID04 左后 | 用户已确认 |
| Motor1 → BLDC A/B | Motor1 → A → 左前 | Motor1 → A → 右后 | 当前 APP 映射与用户确认一致 |
| Motor2 → BLDC A/B | Motor2 → B → 右前 | Motor2 → B → 左后 | 当前 APP 映射与用户确认一致 |
| BLDC A 对应物理轮 | 左前 | 右后 | 用户已确认 |
| BLDC B 对应物理轮 | 右前 | 左后 | 用户已确认 |
| A 路正转对应车辆方向 | 前进 | 后退 | 用户已确认 |
| A 路反转对应车辆方向 | 后退 | 前进 | 用户已确认 |
| B 路正转对应车辆方向 | 前进 | 后退 | 用户已确认 |
| B 路反转对应车辆方向 | 后退 | 前进 | 用户已确认 |
| 舵机目标值增减语义 | ID01：减小下压、增大撑起；ID02：增大下压、减小撑起 | ID03：增大下压、减小撑起；ID04：减小下压、增大撑起 | 依据现有动作源码注释推断，非独立实测 |
| 舵机中位 | ID01/ID02：2048 | ID03/ID04：2048 | 当前源码初始化值 |
| 舵机机械安全范围 | 待确认 | 待确认 | 不能由动作测试中的极值直接认定 |

## 实机确认记录方法

每次只确认一个未知量，不把观察结果直接写进源码：

1. 断开或架空其余执行器，确认被测板和供电范围；具体安全电压、限流值待确认。
2. 下载接口和 CAN 接口的物理边界不纳入当前软件整理范围。
3. BLDC A/B 的轮位和行驶方向已由用户确认；后续代码验证只检查板级配置是否正确应用该映射。
4. 分别给两个舵机发送小范围目标，确认源码推断的上下方向，并确定机械安全范围。
5. 将结果填回本文件，并在实验记录中注明固件 commit、硬件版本、接线版本和测试条件。

## 硬件资料基线

- 从硬件原理图确认：最新原理图 PDF 为 `hardware/驱动工程/电机驱动板.pdf`，文件日期为 2026-04-22。
- 从硬件原理图确认：PDF 元数据来源为 Altium Designer，创建日期为 `2026/4/22`，共 2 页。
- 从硬件原理图确认：对应设计源文件为 `hardware/驱动工程/电机驱动板.SchDoc`。

## 从 firmware 工程确认

| 引脚 | firmware 外设/信号 | 当前配置 | 备注 |
| --- | --- | --- | --- |
| PA0 | ADC1_IN1 | 模拟输入 | firmware 配置为 ADC1 regular rank 1 |
| PA1 | ADC1_IN2 | 模拟输入 | firmware 配置为 ADC1 regular rank 2 |
| PA2 | ADC1_IN3 | 模拟输入 | firmware 配置为 ADC1 regular rank 3 |
| PA3 | GPIO_Output | `A_SLEEP`，上拉，初始高电平 | GPIO 推挽输出 |
| PA4 | GPIO_Output | `B_SLEEP`，上拉，初始高电平 | GPIO 推挽输出 |
| PA7 | GPIO_Output | `B_motor_U`，初始低电平 | B 路六步换相低侧/控制 GPIO，实际对应 DRV8316 输入待确认 |
| PC4 | GPIO_Output | 开漏输出，上拉，初始高电平 | 当前源码用作软件 I2C SCL |
| PC5 | GPIO_Output | 开漏输出，上拉，初始高电平 | 当前源码用作软件 I2C SDA |
| PB0 | GPIO_Output | `B_motor_V`，初始低电平 | B 路六步换相低侧/控制 GPIO，实际对应 DRV8316 输入待确认 |
| PB1 | GPIO_Output | `B_motor_W`，初始低电平 | B 路六步换相低侧/控制 GPIO，实际对应 DRV8316 输入待确认 |
| PB12 | GPIO_Input | `MCU_TIM1_BKIN_IN` | 当前只是 GPIO 输入，未配置为 TIM1 Break |
| PB13 | GPIO_Output | `A_motor_U`，初始低电平 | A 路六步换相低侧/控制 GPIO，原硬件网名为 TIM1_CH1N 相关 |
| PB14 | GPIO_Output | `A_motor_V`，初始低电平 | A 路六步换相低侧/控制 GPIO，原硬件网名为 TIM1_CH2N 相关 |
| PB15 | GPIO_Output | `A_motor_W`，初始低电平 | A 路六步换相低侧/控制 GPIO，原硬件网名为 TIM1_CH3N 相关 |
| PC6 | TIM8_CH1 | PWM | B 路 TIM8 CH1 |
| PC7 | TIM8_CH2 | PWM | B 路 TIM8 CH2 |
| PC8 | TIM8_CH3 | PWM | B 路 TIM8 CH3 |
| PA8 | TIM1_CH1 | PWM | TIM1 CH1 |
| PA9 | TIM1_CH2 | PWM | TIM1 CH2 |
| PA10 | TIM1_CH3 | PWM | TIM1 CH3 |
| PA11 | FDCAN1_RX | FDCAN | FDCAN1 RX |
| PA12 | FDCAN1_TX | FDCAN | FDCAN1 TX |
| PA13 | SWDIO | 调试 | Serial Wire |
| PA14 | SWCLK | 调试 | Serial Wire |
| PB6 | USART1_TX | 半双工单线 UART，开漏，上拉 | 当前源码中 `BSP_servo.c` 使用 USART1 |
| PF0 | RCC_OSC_IN | HSE 外部晶振输入 | firmware 使用 HSE 外部晶振 |
| PF1 | RCC_OSC_OUT | HSE 外部晶振输出 | firmware 使用 HSE 外部晶振 |

## 从硬件原理图确认

| MCU 引脚 | 硬件网名 | 与 firmware 的关系 | 状态 |
| --- | --- | --- | --- |
| PA0 | `A_SOA_OUT` | 对应 ADC1_IN1 | 已确认 |
| PA1 | `A_SOB_OUT` | 对应 ADC1_IN2 | 已确认 |
| PA2 | `A_SOC_OUT` | 对应 ADC1_IN3；同坐标附近还出现 `Encoder_IIC_A_SCL`，需要以原理图连接关系进一步复核 | 硬件网名已确认，是否存在复用/跨线待确认 |
| PA3 | `A_SLEEP` | 对应 firmware `A_SLEEP` GPIO | 已确认 |
| PA4 | `B_SLEEP` | 对应 firmware `B_SLEEP` GPIO | 已确认 |
| PC4 | `Encoder_IIC_B_SCL` | firmware 配置为软件 I2C SCL | 已确认 |
| PC5 | `Encoder_IIC_B_SDA` | firmware 配置为软件 I2C SDA | 已确认 |
| PA7 | `MCU_TIM8_CH1N_OUT` | 当前 CubeMX/firmware 配置为 `B_motor_U` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PB0 | `MCU_TIM8_CH2N_OUT` | 当前 CubeMX/firmware 配置为 `B_motor_V` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PB1 | `MCU_TIM8_CH3N_OUT` | 当前 CubeMX/firmware 配置为 `B_motor_W` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PA8 | `MCU_TIM1_CH1_OUT` | 对应 TIM1_CH1 | 已确认 |
| PA9 | `MCU_TIM1_CH2_OUT` | 对应 TIM1_CH2 | 已确认 |
| PA10 | `MCU_TIM1_CH3_OUT` | 对应 TIM1_CH3 | 已确认 |
| PB13 | `MCU_TIM1_CH1N_OUT` | 当前 CubeMX/firmware 配置为 `A_motor_U` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PB14 | `MCU_TIM1_CH2N_OUT` | 当前 CubeMX/firmware 配置为 `A_motor_V` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PB15 | `MCU_TIM1_CH3N_OUT` | 当前 CubeMX/firmware 配置为 `A_motor_W` GPIO | 硬件网名与当前 GPIO 用途需按 DRV8316 输入脚复核 |
| PC6 | `MCU_TIM8_CH1_OUT` | 对应 TIM8_CH1 | 已确认 |
| PC7 | `MCU_TIM8_CH2_OUT` | 对应 TIM8_CH2 | 已确认 |
| PC8 | `MCU_TIM8_CH3_OUT` | 对应 TIM8_CH3 | 已确认 |
| PA11 | `FDCAN1_RX` | 对应 FDCAN1_RX | 已确认 |
| PA12 | `FDCAN1_TX` | 对应 FDCAN1_TX | 已确认 |
| PA13 | `SWD` | 对应 SWDIO | 已确认 |
| PA14 | `SWC` | 对应 SWCLK | 已确认 |
| PA15 | `Encoder_IIC_A_SCL` | 当前 CubeMX/firmware 未启用 PA15 | 硬件存在，固件未配置 |
| PB9 | `Encoder_IIC_A_SDA` | 当前 CubeMX/firmware 未启用 PB9 | 硬件存在，固件未配置 |
| PB6 | `DATA_STS` | firmware 配置为 USART1 半双工 TX；硬件网名与 firmware 用途不一致 | 待确认 |

## 电机与接口相关映射

- 从硬件原理图确认：`motorA` 接口连接 `A_OUT_U`、`A_OUT_V`、`A_OUT_W`。
- 从硬件原理图确认：`motorB` 接口连接 `B_OUT_U`、`B_OUT_V`、`B_OUT_W`。
- 从硬件原理图确认：A 路驱动输入使用 `MCU_TIM1_CH1_OUT`、`MCU_TIM1_CH1N_OUT`、`MCU_TIM1_CH2_OUT`、`MCU_TIM1_CH2N_OUT`、`MCU_TIM1_CH3_OUT`、`MCU_TIM1_CH3N_OUT`。
- 从硬件原理图确认：B 路驱动输入使用 `MCU_TIM8_CH1_OUT`、`MCU_TIM8_CH1N_OUT`、`MCU_TIM8_CH2_OUT`、`MCU_TIM8_CH2N_OUT`、`MCU_TIM8_CH3_OUT`、`MCU_TIM8_CH3N_OUT`；当前 `.ioc` 已启用 TIM8 CH1/CH2/CH3，原 TIM8_CH1N/CH2N/CH3N 对应引脚当前改为 GPIO。
- 从当前源码确认：`BSP_bldc_6step.*` 中 A 路使用 TIM1 CCR1/2/3 驱动 PA8/PA9/PA10 三路主 PWM，使用 PB13/PB14/PB15 作为 U/V/W 低侧 GPIO。
- 从当前源码确认：`BSP_bldc_6step.*` 中 B 路使用 TIM8 CCR1/2/3 驱动 PC6/PC7/PC8 三路主 PWM，使用 PA7/PB0/PB1 作为 U/V/W 低侧 GPIO。
- 当前 APP 默认 Motor1 映射 BLDC A、Motor2 映射 BLDC B。用户已确认：前板 A=左前、B=右前，后板 A=右后、B=左后。
- 用户已确认：前板 A/B 正转为车辆前进、反转为后退；后板因镜像放置，A/B 正转为车辆后退、反转为前进。
- 从硬件原理图确认：存在 `IICA`、`IICB` 两个 4Pin 编码器接口。
- 从硬件原理图确认：存在 `CAN` 接口，CAN 总线上有 `120R` 终端电阻和 `PESD1CAN` 保护器件。
- 从硬件原理图确认：存在 `XT60/12V_IN` 电源输入相关连接；实际母线电压和安全测试电压仍待确认。

## 外设配置摘要

- 从 firmware 工程确认：TIM1 为中心对齐模式 1，Period `4249`，RepetitionCounter `1`，DeadTime `0`，TRGO 为 update。
- 从 firmware 工程确认：TIM8 为中心对齐模式 1，Period `4249`，RepetitionCounter `1`，DeadTime `0`，TRGO 为 update。
- 从 firmware 工程确认：TIM1/TIM8 当前意图为 `3PWM + 3GPIO`；若 DRV8316 硬件固定为 `6x PWM`，需按 DRV8316 `6x PWM` 真值表显式控制 GPIO。
- 从 firmware 工程确认：ADC1 为 12 位，扫描 3 路 regular conversion，外部触发为 TIM1 CC1 上升沿。
- 从当前源码确认：FDCAN1 为 FD+BRS，`fdcan.c` 中扩展滤波器数量为 `2`，用于本板节点 ID 和广播 ID；`.ioc` 中仍记录 `FDCAN1.ExtFiltersNbr=1`，后续使用 CubeMX 重新生成前需同步。
- 从 firmware 工程确认：USART1 为半双工单线，波特率 `1000000`，FIFO 使能，RX/TX DMA 使用 DMA1 Channel1/Channel2。
- 从 firmware 工程确认：工程未启用硬件 I2C 外设；当前源码通过 GPIO 模拟 I2C 访问 AS5600。
- 从硬件原理图确认：PC4/PC5 对应 `Encoder_IIC_B_SCL/SDA`，当前源码未区分目标是 A 编码器还是 B 编码器。

## 待确认

- PA2 附近硬件文本同时出现 `A_SOC_OUT` 和 `Encoder_IIC_A_SCL`，实际连接关系需用 Altium 源文件或人工原理图视图进一步复核：待确认。
- 当前 AS5600 目标接口是 `IICA` 还是 `IICB`：待确认。
- PB6 在 firmware 中作为 USART1 半双工，在硬件原理图中显示为 `DATA_STS`，实际外接设备和协议用途：待确认。
- TIM1 三相 PWM 与实际电机 U/V/W 相序、驱动芯片输入脚极性之间的对应关系：待确认。
- TIM8 三相 PWM 与实际电机 U/V/W 相序、驱动芯片输入脚极性之间的对应关系：待确认。
- A/B 两路 `INHx/INLx` 与 MCU PWM/GPIO 的逐项对应关系：待确认。
- A_SLEEP/B_SLEEP 对应的驱动芯片有效电平和安全状态：待确认。
- ID01~ID04 舵机的机械安全位置范围：待确认。
- 现有动作源码所表达的舵机上下方向仍需实机小范围验证。
