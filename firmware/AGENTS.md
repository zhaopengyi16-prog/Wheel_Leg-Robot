# 固件目录 Codex 规则

## 必读顺序

修改固件前必须先读取：

1. 仓库根目录 `README.md`。
2. 仓库根目录 `AGENTS.md`。
3. 本文件。
4. `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/README.md`。
5. `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/docs/EXECUTION_LAYER_BASELINE.md`。
6. 与任务相关的工程文档，例如 `API_BOUNDARY_REFERENCE.md`、`BOARD_MAPPING_CONFIRMATION.md`、`PIN_MAPPING.md`、`MOTOR_PARAMETERS.md`、`BUILD_AND_FLASH.md`。

## 当前方向

- 历史工程目标曾记录为编码器有感电压模式 FOC；截至 2026-06-05，当前主线为基于 TIM1/TIM8 的 A/B 双电机开环六步换相驱动。
- 当前六步换相业务模块已接入主流程，TIM6 作为 1ms 软件换相 Tick；用户反馈当前电机测试可正常运转，但受测试条件限制，目前仅前部两个电机具备驱动测试条件。
- 当前只能描述为“开环六步换相测试可运行”，不允许描述为闭环驱动、四电机全局驱动或整车控制已经完成验证。
- 用户已确认 DRV8316 当前硬件模式为 `6PWM`，且硬件层面已验证可行；前板 A=左前、B=右前，后板 A=右后、B=左后；B 路底层相序和硬件保护链路仍为待确认。
- 当前阶段不包含电流环、速度环、位置环、力矩环和 ROS2 联调。
- 后续 FOC 代码开发必须小步推进，每一步都先说明目标、影响范围和验证方式。
- 当前执行层基线和 APP/BSP 边界以 `EXECUTION_LAYER_BASELINE.md`、`API_BOUNDARY_REFERENCE.md` 为准；归档目录 `docs/archive/` 只作为历史过程记录。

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

## C 源码风格与注释约束

- 新增或整理 `Core/Inc`、`Core/Src` 中的用户代码时，默认模仿现有 `BSP_fdcan.*`、`BSP_servo.*` 的文件组织、命名和注释风格，不另造一套无关格式。
- `.h`、`.c` 文件顶部使用 Doxygen 文件头，至少包含 `@file`、`@brief`；说明仍待确认的行为时使用 `@note`，不得在注释中把推测写成事实。
- 使用清晰的区块注释划分 Includes、宏定义、类型定义、变量、私有函数和公开函数；同一文件内区块格式应保持一致。
- 公开函数和关键私有函数使用 Doxygen 注释，按需包含 `@brief`、`@param`、`@retval`、`@note`；无返回值函数不虚构 `@retval`。
- 函数内部对协议解析、状态转换、方向映射、硬件下发等关键步骤使用简短中文步骤注释；显而易见的赋值、分支和返回不重复解释。
- 注释重点说明“为什么”“单位”“调用上下文”“副作用”和“安全边界”，不逐行翻译代码，不保留失效、注释掉的大段旧实现。
- API、类型和宏使用对应模块前缀，例如 `APP_`、`BSP_`；私有函数声明为 `static`，只在确有跨模块调用需求时放入头文件。
- 函数原型显式写参数列表；无参数函数使用 `(void)`。指针在使用前检查是否为空；只读输入优先使用 `const`。
- 大括号、缩进和空行遵循当前 STM32 用户源码风格：4 空格缩进，函数与控制块的大括号独占一行；不在同一行堆叠多个语句。
- 数值常量标注类型后缀和语义；硬件参数、限幅、时间和协议值应通过命名宏或配置结构表达，未经确认的安全值不得固化为事实。
- 修改代码后同步更新失效注释和相关 firmware 文档，并执行静态符号检查、`git diff --check`；无法完成 Keil 编译时明确记录“待本机验证”。
