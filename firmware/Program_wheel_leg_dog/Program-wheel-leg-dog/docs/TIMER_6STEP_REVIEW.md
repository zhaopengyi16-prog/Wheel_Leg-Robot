# TIM1/TIM8 六步换相定时器审查

本文记录 2026-06-05 基于当前 `.ioc`、CubeMX 生成代码、STM32G431 数据手册和 DRV8316 数据手册进行的定时器驱动审查。本文只记录可复核事实；无法从工程或数据手册确认的硬件状态写“待确认”。

## 当前目标

- 用户已确认：`.ioc` 已更新，计划采用六步换相方式进行全局驱动。
- 用户已确认：CubeMX 中配置了 TIM1 和 TIM8。
- 用户已确认：当前软件意图是 `3PWM + 3GPIO` 模式实现六步换相驱动。
- 用户已确认：DRV8316 当前硬件模式为 `6PWM`，且硬件层面已验证可行。
- 用户反馈：当前六步换相测试中电机可正常运转；受测试条件限制，目前仅前部两个电机具备驱动测试条件。

## 数据手册依据

- STM32G431 数据手册来源：ST 官方 `STM32G431x6/x8/xB` datasheet，`https://www.st.com/resource/en/datasheet/stm32g431r6.pdf`。
- DRV8316 数据手册来源：TI 官方 `DRV8316 Three-Phase Integrated FET Motor Driver` datasheet，`https://www.ti.com/lit/ds/symlink/drv8316.pdf`。
- STM32G431 数据手册确认：STM32G431x6/x8/xB 包含 TIM1 和 TIM8 两个 advanced motor control timer，支持中心对齐 PWM、互补输出、死区和刹车/急停相关功能。
- DRV8316 数据手册确认：器件支持 `6x PWM` 和 `3x PWM` 控制接口。
- DRV8316 `6x PWM` 真值表要点：`INLx=0, INHx=1` 输出高；`INLx=1, INHx=0` 输出低；`INLx=0, INHx=0` 和 `INLx=1, INHx=1` 为 Hi-Z。
- DRV8316 `3x PWM` 真值表要点：`INLx=0` 时该相 Hi-Z；`INLx=1, INHx=0` 输出低；`INLx=1, INHx=1` 输出高。
- 结论：如果板上 DRV8316 MODE 硬件脚固定在 `6x PWM`，则软件必须按 `6x PWM` 真值表驱动 `INHx/INLx`，不能按 `3x PWM` 真值表解释低侧 GPIO。

## 从当前 IOC 确认

| 项目 | 当前配置 | 审查结论 |
| --- | --- | --- |
| MCU | `STM32G431RBT6` / `LQFP64` | 与当前工程目标一致 |
| TIM1 | CH1/CH2/CH3 PWM，中心对齐，ARR `4249`，RCR `1`，TRGO Update | 可作为 A 路三路 PWM 基础 |
| TIM8 | CH1/CH2/CH3 PWM，中心对齐，ARR `4249`，RCR `1`，TRGO Update | 可作为 B 路三路 PWM 基础 |
| TIM1 PWM 引脚 | PA8/PA9/PA10 | 对应 `TIM1_CH1/CH2/CH3` |
| TIM1 低侧 GPIO | PB13/PB14/PB15 | 当前作为普通 GPIO 输出，标签为 `A_motor_U/V/W` |
| TIM8 PWM 引脚 | PC6/PC7/PC8 | 对应 `TIM8_CH1/CH2/CH3` |
| TIM8 低侧 GPIO | PA7/PB0/PB1 | 当前作为普通 GPIO 输出，标签为 `B_motor_U/V/W` |
| TIM1 DeadTime | 生成代码中为 `0` | 对 `3PWM+GPIO` 软件模式不直接提供死区；若按 `6x PWM` 互补硬件模式则不够 |
| TIM8 DeadTime | 生成代码中为 `0` | 同 TIM1 |
| TIM1 BKIN | PB12 配置为 GPIO input，未接入 TIM1 Break | 有硬件刹车输入命名，但当前未启用 TIM Break |
| TIM8 中断 | 当前未启用 | 如果 B 路也需要定时控制循环，需补充或明确由 TIM1 统一调度 |

## 频率推导

- 从 `.ioc` 确认：APB2 timer clock 为 `170 MHz`。
- TIM1/TIM8 Prescaler 均为 `0`，ARR 均为 `4249`，中心对齐计数。
- PWM 频率按 `170 MHz / (2 * (4249 + 1))` 计算约为 `20 kHz`。
- RCR 为 `1` 会影响 update event/中断节拍；如果控制循环依赖 update interrupt，需要实测或按参考手册进一步确认实际中断频率。
- 当前 BLDC 六步模块不依赖 TIM1/TIM8 update interrupt 做换相，而是由 TIM6 1ms update interrupt 提供基础 Tick。
- 当前前驱测试使用 `step_period_ms=5U`，即每 5 个 TIM6 Tick 推进一步换相；该值只记录当前测试参数，不代表最终机械转速能力或中高速性能上限。

## 发现的问题

| 编号 | 位置 | 问题 | 影响 |
| --- | --- | --- | --- |
| TMR-001 | `Core/Src/BSP_foc_openloop.c` | `BSP_FOC_TIM1_Init()` 仍调用 `HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1/2/3)`，但 PB13/PB14/PB15 已经被 CubeMX 配置为普通 GPIO。 | 历史 FOC/测试路径问题；当前主流程不再调用 `BSP_FOC_TIM1_Init()`，改走 `BSP_BLDC_6Step_Init()`。 |
| TMR-002 | `Core/Inc/BSP_foc_openloop.h` | `PHASE_A/B/C_ENABLE/DISABLE()` 仍通过 `TIM1->CCER` 操作 `CCxE/CCxNE`。 | 历史 FOC/测试路径问题；当前 BLDC 主路径使用显式 GPIO 控制低侧。 |
| TMR-003 | `Core/Src/BSP_foc_openloop.c` | `SixStep_Output()` 只写 TIM1 CCR 和 CCER，没有按 GPIO 真值表驱动 A 路低侧 GPIO。 | 历史 FOC/测试路径问题；当前 BLDC 主路径使用 `BLDC_SetPhase_A/B()` 输出 A/B 六步表。 |
| TMR-004 | `Core/Src/main.c` | 早期主流程只调用 `BSP_FOC_TIM1_Init()`，没有 TIM8 启动函数。 | 已由当前主流程规避：`BSP_BLDC_6Step_Init()` 会启动 TIM1/TIM8 三路主 PWM，TIM6 由 `main.c` 启动。 |
| TMR-005 | `Program-wheel-leg-dog.ioc` / `Core/Src/tim.c` | TIM1 启用了 update IRQ，但 `HAL_TIM_Base_Start_IT(&htim1)` 在旧路径中被注释。TIM8 未启用 update IRQ。 | 当前 BLDC 换相不依赖 TIM1/TIM8 update IRQ，而由 TIM6 1ms Tick 调度。 |
| TMR-006 | `Program-wheel-leg-dog.ioc` | `ProjectManager.functionlistsort` 未包含 `MX_TIM8_Init`，但生成的 `main.c` 已调用 `MX_TIM8_Init()`。 | CubeMX 元数据存在不同步迹象，后续重新生成代码前建议复核。 |
| TMR-007 | `.ioc` / `Core/Src/main.c` | `.ioc` 记录 HSE 外部晶振配置，生成的 `SystemClock_Config()` 当前使用 HSI PLL。 | 当前 PWM 频率仍由生成代码配置到 170 MHz 推导，但工程时钟配置与 `.ioc` 记录不一致，需在 CubeMX 中重新确认。 |
| TMR-008 | `Core/Src/tim.c` | TIM1 `AutoReloadPreload=ENABLE`，TIM8 `AutoReloadPreload=DISABLE`。 | 两路配置不完全一致；如果运行时只改 CCR 影响不大，若运行时改 ARR 会产生不同步行为。 |
| TMR-009 | `Core/Src/tim.c` | TIM8 PWM GPIO 速度为 `GPIO_SPEED_FREQ_LOW`，TIM1 为 `GPIO_SPEED_FREQ_HIGH`。 | 对 20 kHz PWM 通常未必立刻失效，但两路边沿速度不一致，建议按硬件 EMI/波形需求统一确认。 |
| TMR-010 | `Core/Src/BSP_foc_openloop.c` | ADC 配置是 regular channels + TIM1 CC1 触发，但初始化代码调用 `HAL_ADCEx_InjectedStart()`。 | 属于采样时序/ADC 配置不一致问题；虽然不是定时器输出错误，但会影响后续同步采样。 |

## 当前 BLDC 主路径状态

- `BSP_BLDC_6Step_Init()` 当前负责启动 TIM1/TIM8 CH1/CH2/CH3 主 PWM、初始化 A/B 低侧 GPIO 和内部状态；初始化后 A/B 默认全关断。
- `main.c` 在 BLDC 初始化后调用 `HAL_TIM_Base_Start_IT(&htim6)` 启动 TIM6 1ms 中断。
- 工程中当前唯一的 `HAL_TIM_PeriodElapsedCallback()` 位于 `stm32g4xx_it.c`，当 `htim->Instance == TIM6` 时调用 `BSP_BLDC_6Step_Task_1ms()`。
- TIM6 Tick 内只执行轻量状态机、软启停 duty 斜坡、A/B 独立换相周期计数和 CCR/GPIO 输出；不执行 CAN、舵机、AS5600、日志、`HAL_Delay()` 或复杂计算。
- 当前 `main.c` 主循环包含临时前驱测试代码，使用 `duty=2500U`、`step_period_ms=5U` 进行前进、后退和差速转向验证；该测试不是正式运动控制入口。

## 建议修正方向

### 如果继续使用 DRV8316 硬件 `6x PWM`

- 保留 TIM1/TIM8 CH1/CH2/CH3 作为 `INHA/INHB/INHC` 的 PWM 输出。
- 将 PB13/PB14/PB15 和 PA7/PB0/PB1 明确作为 `INLA/INLB/INLC` GPIO 控制脚。
- 六步换相表必须按 DRV8316 `6x PWM` 真值表写：高侧 PWM 相应 `INHx` 输出 PWM，低侧导通相应 `INLx=1` 且 `INHx=0`，悬空相 `INHx/INLx` 组合置为 Hi-Z。
- 删除或停止使用 `HAL_TIMEx_PWMN_Start()` 和 `CCxNE` 宏来表达低侧控制，改为显式 GPIO 写脚。
- 若需要两路电机，全局初始化应分别启动 TIM1 和 TIM8 的三路 PWM，并分别维护 A/B 两套路 GPIO 换相表。

### 如果改用 DRV8316 `3x PWM`

- 需要确认硬件 MODE/RMODE 或 SPI 配置已切换到 `3x PWM`。
- 软件可使用 `INLx=1` 使能该相、`INHx=PWM/0/1` 控制输出；`INLx=0` 表示该相 Hi-Z。
- 当前用户已确认硬件为 `6PWM` 模式，因此本分支当前标记为待确认，不作为默认结论。

## 进入实机输出前必须确认

- A/B 两路 DRV8316 的 MODE/RMODE 实际硬件状态。
- TIM1/TIM8 三相 PWM 与 DRV8316 `INHA/INHB/INHC` 的准确对应关系。
- PB13/PB14/PB15、PA7/PB0/PB1 与 DRV8316 `INLA/INLB/INLC` 的准确对应关系。
- 六步换相 U/V/W 相序和电机接口实际接线。
- `nSLEEP`、`nFAULT`、BKIN/保护链路和急停策略。
- 是否由 TIM1 update 统一调度 A/B 两路，还是 TIM1/TIM8 各自调度。
