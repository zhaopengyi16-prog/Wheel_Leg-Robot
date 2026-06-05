#ifndef __BSP_BLDC_6STEP_H__
#define __BSP_BLDC_6STEP_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

// 用户后续可按实机安全边界调小该值；最终 duty 还会受 TIM1/TIM8 ARR 限制。
#define BLDC_6STEP_SAFE_DUTY_MAX UINT16_MAX
#define BLDC_6STEP_DUTY_RAMP_STEP 20U
#define BLDC_6STEP_DEFAULT_STEP_PERIOD_MS 1U
#define BLDC_6STEP_MIN_STEP_PERIOD_MS 1U

typedef enum
{
    BLDC_STATE_DISABLED = 0,
    BLDC_STATE_READY,
    BLDC_STATE_STARTING,
    BLDC_STATE_RUNNING,
    BLDC_STATE_SOFT_STOP,
    BLDC_STATE_DIRECTION_CHANGE,
    BLDC_STATE_ESTOP_LATCHED,
    BLDC_STATE_FAULT
} BLDC_State_t;

typedef enum
{
    BLDC_DIR_FORWARD = 0,
    BLDC_DIR_REVERSE
} BLDC_Direction_t;

typedef struct
{
    BLDC_State_t state;
    BLDC_Direction_t direction;
    uint8_t step;
    uint16_t actual_duty;
    uint16_t target_duty;
    uint16_t step_period_ms;
    uint8_t estop;
    uint8_t fault;
} BLDC_Status_t;

/**
 * @brief 初始化双路 BLDC 六步换相输出
 * @note  只启动 PWM 外设并保持 A/B 两路全关，不启动 TIM6，不会自动让电机转动。
 */
void BSP_BLDC_6Step_Init(void);

/**
 * @brief 兼容启动接口，默认正转和默认换相周期
 */
void BSP_BLDC_6Step_StartMotorA(uint16_t duty);
void BSP_BLDC_6Step_StartMotorB(uint16_t duty);

/**
 * @brief 更新 A/B 电机六步开环命令
 * @param duty PWM 占空比计数值，0 表示请求软停止
 * @param step_period_ms 每推进一个换相步的间隔，单位 ms，最小按 1ms 处理
 * @param dir 目标方向；运行中反向会先软停止，再切换方向并重新启动
 */
void BSP_BLDC_6Step_SetMotorA(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir);
void BSP_BLDC_6Step_SetMotorB(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir);

/**
 * @brief 请求 A/B 电机软停止
 */
void BSP_BLDC_6Step_StopMotorA(void);
void BSP_BLDC_6Step_StopMotorB(void);

/**
 * @brief 全局急停锁存与解除
 */
void BSP_BLDC_6Step_EStop(void);
void BSP_BLDC_6Step_ClearEStop(void);

/**
 * @brief 后续 CAN 超时可调用的安全停机入口
 */
void BSP_BLDC_6Step_CanTimeoutStop(void);

/**
 * @brief 读取 A/B 电机状态快照
 */
void BSP_BLDC_6Step_GetStatusA(BLDC_Status_t *status);
void BSP_BLDC_6Step_GetStatusB(BLDC_Status_t *status);

/**
 * @brief TIM6 1ms 中断中调用的轻量换相任务
 * @note  中断内只做轻量状态机和换相输出，不放通信、编码器读取、阻塞等待或日志输出。
 */
void BSP_BLDC_6Step_Task_1ms(void);

/**
 * @brief A/B 两路直接换相输出
 * @param step 六步换相步号，范围 1~6
 * @param duty PWM 占空比计数值
 */
void BLDC_SetPhase_A(uint8_t step, uint16_t duty);
void BLDC_SetPhase_B(uint8_t step, uint16_t duty);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_BLDC_6STEP_H__ */
