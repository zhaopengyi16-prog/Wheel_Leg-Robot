# 固件目录 Codex 规则

## 必读顺序

修改固件前必须先读取：

1. 仓库根目录 `README.md`。
2. 仓库根目录 `AGENTS.md`。
3. 本文件。
4. `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/README.md`。
5. `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/docs/PROJECT_STATUS.md`。
6. 与任务相关的工程文档，例如 `PIN_MAPPING.md`、`FOC_PLAN.md`、`ENCODER_AS5600.md`、`MOTOR_PARAMETERS.md`、`BUILD_AND_FLASH.md`。

## 当前方向

- 历史工程目标曾记录为编码器有感电压模式 FOC；截至 2026-06-05，当前主线为基于 TIM1/TIM8 的 A/B 双电机开环六步换相驱动。
- 当前六步换相业务模块已接入主流程，TIM6 作为 1ms 软件换相 Tick；用户反馈当前电机测试可正常运转，但受测试条件限制，目前仅前部两个电机具备驱动测试条件。
- 当前只能描述为“开环六步换相测试可运行”，不允许描述为闭环驱动、四电机全局驱动或整车控制已经完成验证。
- 用户已确认 DRV8316 当前硬件模式为 `6PWM`，且硬件层面已验证可行；B 路相序、整车 A/B 左右或前后对应关系、硬件保护链路仍为待确认。
- 当前阶段不包含电流环、速度环、位置环、力矩环和 ROS2 联调。
- 后续 FOC 代码开发必须小步推进，每一步都先说明目标、影响范围和验证方式。

## 禁止事项

- 不允许猜测硬件参数、接线、外设用途、FOC 参数、CAN ID、控制周期或实验结论。
- 不允许在 `main` 上直接实验 FOC；实验性 FOC 代码必须先经用户明确确认范围。
- 不允许未经用户允许修改 `.ioc`、PWM、时钟、中断、DMA、ADC、FDCAN、USART 和 Keil 工程配置。
- 不允许擅自修改 `Core/`、`Drivers/`、`MDK-ARM/`、`RTE/` 中的业务代码、启动文件、工程配置或驱动库文件。
- 不允许清理、移动、复制或重命名旧 STM32 工程。
- 不允许把 Keil/MDK 编译产物当作源码处理。
- 不允许执行 `git add`、`git commit`、`git push`、`git reset`、`git rebase`，除非用户明确要求。

## 读取建议

- 查看工程基线时优先读取 `.ioc`、`.mxproject`、`MDK-ARM/*.uvprojx`。
- 查看引脚和外设时优先读取 `.ioc`、`Core/Inc/main.h`、`Core/Src/gpio.c`、`Core/Src/tim.c`、`Core/Src/adc.c`、`Core/Src/fdcan.c`、`Core/Src/usart.c`。
- 查看当前已有 FOC/编码器代码时优先读取 `Core/Inc/BSP_foc_openloop.h`、`Core/Src/BSP_foc_openloop.c`、`Core/Inc/BSP_5600iic.h`、`Core/Src/BSP_5600iic.c`。
- 所有无法从工程文件或用户确认中得到的信息，必须写“待确认”。
