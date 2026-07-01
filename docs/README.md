# 文档目录

本目录用于保存轮腿机器人整机研发的项目级文档。文档应优先记录可复核事实；无法确认的信息必须写“待确认”。

## 文档索引

- [项目范围](PROJECT_SCOPE.md)
- [系统架构](ARCHITECTURE.md)
- [路线图](ROADMAP.md)
- [通信协议](COMMUNICATION_PROTOCOL.md)
- [版本兼容矩阵](VERSION_COMPATIBILITY.md)
- [系统基线](SYSTEM_BASELINE.md)
- [云端同步记录](CLOUD_SYNC_LOG.md)
- [固件 TIM1/TIM8 六步换相定时器审查](../firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/docs/archive/TIMER_6STEP_REVIEW.md)

## 已有资料

- `FDCAN-communicate text/`：已有通信协议原始资料；当前协议说明以 [COMMUNICATION_PROTOCOL.md](COMMUNICATION_PROTOCOL.md) 和 firmware 当前源码为准。
- `firmware/Program_wheel_leg_dog/Program-wheel-leg-dog/docs/archive/TIMER_6STEP_REVIEW.md`：记录 TIM1/TIM8 `3PWM + 3GPIO` 六步换相配置审查、DRV8316 `6PWM` 硬件模式注意事项和历史待修正项。

## 维护规则

- 文档默认使用中文。
- 设计结论需要注明依据来源。
- 硬件参数、机械参数、接口定义和实验结论未确认前不得写成确定事实。
