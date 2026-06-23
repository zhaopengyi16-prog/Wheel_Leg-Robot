# 构建与烧录

本文只保留当前维护需要的 Keil Target、编译和烧录要点。

## 工程入口

| 项目 | 路径/值 |
| --- | --- |
| Keil 工程 | `MDK-ARM/Program-wheel-leg-dog.uvprojx` |
| CubeMX 配置 | `Program-wheel-leg-dog.ioc` |
| MCU | `STM32G431RBTx` |
| Keil / MDK | Keil v5 |
| ARMCLANG | V6.16 |
| HEX 输出 | `.uvprojx` 中已启用 `CreateHexFile=1` |

## Target 选择

| 目标板 | Keil Target | 编译宏 | CAN 节点 |
| --- | --- | --- | --- |
| 前板 | `Program-wheel-leg-dog-front` | `APP_BOARD_ROLE=1` | `0x01` |
| 后板 | `Program-wheel-leg-dog-rear` | `APP_BOARD_ROLE=2` | `0x02` |

前/后板不要通过手改源码切换。Keil Target 里的 `APP_BOARD_ROLE` 优先于 `APP_BoardConfig.h` 的默认值。

## 编译步骤

1. 打开 `MDK-ARM/Program-wheel-leg-dog.uvprojx`。
2. 选择目标板对应 Target。
3. 执行 Rebuild。
4. 确认无 error。
5. 下载前再次确认当前 Target 是否对应实际板子。

切换前/后板 Target 后应重新编译，避免沿用上一次目标的宏定义产物。

## 烧录要点

- 前板烧录 `Program-wheel-leg-dog-front`。
- 后板烧录 `Program-wheel-leg-dog-rear`。
- 下载接口、供电顺序、调试器型号和 Flash Download 详细配置：待确认。
- 不提交 Keil/MDK 编译产物。

## 当前已验证

- 前板单板 CAN 控制符合预期。
- 后板单板 CAN 控制符合预期。
- 广播帧同步控制符合当前最低预期。

## 当前注意项

- 当前 `.ioc` 中 `FDCAN1.ExtFiltersNbr=1`，源码 `fdcan.c` 已使用 `2`，后续如用 CubeMX 重新生成代码，需要先同步该配置。
- 当前六步换相由 TIM6 中断调度；调试时可在 `BSP_BLDC_6Step_Task_1ms()` 观察 Tick 是否运行。
