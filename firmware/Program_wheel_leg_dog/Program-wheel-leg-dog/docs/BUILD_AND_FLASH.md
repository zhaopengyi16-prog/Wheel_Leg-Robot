# 构建与烧录

本文记录构建和烧录上下文。当前只写已确认事实和预留项，不生成或修改编译产物。

## 用户已确认

- STM32CubeMX 版本为 6.17。
- Keil / MDK 版本为 Keil v5。

## 从工程文件确认

- CubeMX 配置文件：`Program-wheel-leg-dog.ioc`。
- `.ioc` 中 `MxCube.Version=6.17.0`。
- `.ioc` 中 `ProjectManager.TargetToolchain=MDK-ARM V5.32`。
- `.ioc` 中 `ProjectManager.FirmwarePackage=STM32Cube FW_G4 V1.6.2`。
- Keil 工程文件：`MDK-ARM/Program-wheel-leg-dog.uvprojx`。
- Keil Pack：`Keil.STM32G4xx_DFP.2.2.0`。
- ARMCLANG：`V6.16`。
- 输出目录：`MDK-ARM/Program-wheel-leg-dog/`。
- 工程配置会生成 HEX 文件：`.uvprojx` 中 `CreateHexFile=1`。

## 版本记录

| 项目 | 当前记录 | 来源 |
| --- | --- | --- |
| STM32CubeMX | 6.17 / 6.17.0 | 用户确认 / `.ioc` |
| STM32Cube FW_G4 | V1.6.2 | `.ioc` |
| HAL Driver | V1.2.6 | `stm32g4xx_hal.c` |
| Keil / MDK | Keil v5 | 用户确认 |
| MDK TargetToolchain | MDK-ARM V5.32 | `.ioc` |
| Keil DFP Pack | Keil.STM32G4xx_DFP.2.2.0 | `.uvprojx` |
| ARMCLANG | V6.16 | `.uvprojx` |

## 编译步骤

待确认。

建议后续由用户确认以下内容后再补充：

- 使用 Keil GUI 还是命令行构建。
- 本机 Keil 安装路径。
- 是否需要重新由 CubeMX 生成代码。
- 是否允许生成或清理 `MDK-ARM/Program-wheel-leg-dog/` 下的编译产物。

## 烧录步骤

待确认。

建议后续由用户确认以下内容后再补充：

- 调试器型号，例如 ST-LINK：待确认。
- 连接方式、供电方式和目标板上电顺序：待确认。
- Keil Flash Download 配置：待确认。
- 是否使用 STM32CubeProgrammer：待确认。

## 常见错误记录

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 待确认 | 待确认 | 待确认 |

## 注意事项

- 不提交 Keil/MDK 编译产物。
- 不在未确认时修改 `.ioc`、`.uvprojx`、`.uvoptx` 或启动文件。
- 构建和烧录前先确认当前工作区是否存在未完成源码改动。
