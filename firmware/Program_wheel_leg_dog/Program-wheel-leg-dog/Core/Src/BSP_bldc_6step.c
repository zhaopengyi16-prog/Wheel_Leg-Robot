#include "BSP_bldc_6step.h"
#include "tim.h"
#include "gpio.h"

typedef enum
{
    BLDC_MOTOR_A = 0,
    BLDC_MOTOR_B
} BLDC_MotorId_t;

typedef struct
{
    BLDC_State_t state;
    BLDC_Direction_t direction;
    BLDC_Direction_t target_direction;
    uint8_t step;
    uint16_t actual_duty;
    uint16_t target_duty;
    uint16_t pending_duty;
    uint16_t step_period_ms;
    uint16_t tick_ms;
    uint8_t estop;
    uint8_t fault;
    uint8_t pending_restart;
    uint8_t output_active;
} BLDC_6Step_Motor_t;

// 状态会在主流程接口和 TIM6 中断中同时访问，公开 API 使用短临界区保护。
static volatile BLDC_6Step_Motor_t motor_a;
static volatile BLDC_6Step_Motor_t motor_b;

static void BLDC_AllOff_A(void);
static void BLDC_AllOff_B(void);
static void BLDC_ResetMotor(volatile BLDC_6Step_Motor_t *motor);
static void BLDC_RequestCommand(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id,
                                uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir);
static void BLDC_RequestStop(volatile BLDC_6Step_Motor_t *motor);
static void BLDC_UpdateMotor_1ms(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id);
static void BLDC_UpdateActiveDuty(BLDC_MotorId_t id, uint8_t step, uint16_t duty);

static void BLDC_Lock(void)
{
    HAL_NVIC_DisableIRQ(TIM6_DAC_IRQn);
}

static void BLDC_Unlock(void)
{
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
}

static uint16_t BLDC_MinU16(uint16_t a, uint16_t b)
{
    return (a < b) ? a : b;
}

static uint16_t BLDC_GetPwmMax(BLDC_MotorId_t id)
{
    uint16_t arr = (id == BLDC_MOTOR_A) ? (uint16_t)__HAL_TIM_GET_AUTORELOAD(&htim1)
                                        : (uint16_t)__HAL_TIM_GET_AUTORELOAD(&htim8);
    return BLDC_MinU16(arr, (uint16_t)BLDC_6STEP_SAFE_DUTY_MAX);
}

static uint16_t BLDC_LimitDuty(BLDC_MotorId_t id, uint16_t duty)
{
    uint16_t pwm_max = BLDC_GetPwmMax(id);
    return (duty > pwm_max) ? pwm_max : duty;
}

static uint16_t BLDC_LimitStepPeriod(uint16_t step_period_ms)
{
    return (step_period_ms < BLDC_6STEP_MIN_STEP_PERIOD_MS) ? BLDC_6STEP_MIN_STEP_PERIOD_MS : step_period_ms;
}

static uint16_t BLDC_RampToward(uint16_t actual, uint16_t target)
{
    uint16_t ramp_step = (BLDC_6STEP_DUTY_RAMP_STEP == 0U) ? 1U : BLDC_6STEP_DUTY_RAMP_STEP;

    if (actual < target) {
        uint16_t next = actual + ramp_step;
        return (next > target || next < actual) ? target : next;
    }

    if (actual > target) {
        return ((actual - target) > ramp_step) ? (uint16_t)(actual - ramp_step) : target;
    }

    return actual;
}

static uint8_t BLDC_NextStep(uint8_t step, BLDC_Direction_t dir)
{
    if (dir == BLDC_DIR_REVERSE) {
        return (step <= 1U) ? 6U : (uint8_t)(step - 1U);
    }

    step++;
    return (step > 6U) ? 1U : step;
}

static void BLDC_OutputPhase(BLDC_MotorId_t id, uint8_t step, uint16_t duty)
{
    if (id == BLDC_MOTOR_A) {
        BLDC_SetPhase_A(step, duty);
    } else {
        BLDC_SetPhase_B(step, duty);
    }
}

static void BLDC_AllOff(BLDC_MotorId_t id)
{
    if (id == BLDC_MOTOR_A) {
        BLDC_AllOff_A();
    } else {
        BLDC_AllOff_B();
    }
}

static void BLDC_ResetMotor(volatile BLDC_6Step_Motor_t *motor)
{
    motor->state = BLDC_STATE_READY;
    motor->direction = BLDC_DIR_FORWARD;
    motor->target_direction = BLDC_DIR_FORWARD;
    motor->step = 1U;
    motor->actual_duty = 0U;
    motor->target_duty = 0U;
    motor->pending_duty = 0U;
    motor->step_period_ms = BLDC_6STEP_DEFAULT_STEP_PERIOD_MS;
    motor->tick_ms = 0U;
    motor->estop = 0U;
    motor->fault = 0U;
    motor->pending_restart = 0U;
    motor->output_active = 0U;
}

/**
 * @brief A 路全关断：TIM1 上桥 PWM 清零，PB13/PB14/PB15 下桥 GPIO 拉低
 */
static void BLDC_AllOff_A(void)
{
    TIM1->CCR1 = 0U;
    TIM1->CCR2 = 0U;
    TIM1->CCR3 = 0U;
    GPIOB->BRR = (A_motor_U_Pin | A_motor_V_Pin | A_motor_W_Pin);
}

/**
 * @brief B 路全关断：TIM8 上桥 PWM 清零，PA7/PB0/PB1 下桥 GPIO 拉低
 */
static void BLDC_AllOff_B(void)
{
    TIM8->CCR1 = 0U;
    TIM8->CCR2 = 0U;
    TIM8->CCR3 = 0U;
    B_motor_U_GPIO_Port->BRR = B_motor_U_Pin;
    GPIOB->BRR = (B_motor_V_Pin | B_motor_W_Pin);
}

/**
 * @brief A 路 BLDC 6步换相控制
 * @param step 当前步数，范围 1~6
 * @param duty PWM 占空比计数值
 * @note  该表来自用户已单独验证成功的 TIM1 六步换相代码，不能擅自调整相序。
 */
void BLDC_SetPhase_A(uint8_t step, uint16_t duty)
{
    duty = BLDC_LimitDuty(BLDC_MOTOR_A, duty);
    BLDC_AllOff_A();

    switch (step) {
        case 1U: // U进 V出
            TIM1->CCR1 = duty;
            GPIOB->BSRR = A_motor_V_Pin;
            break;
        case 2U: // U进 W出
            TIM1->CCR1 = duty;
            GPIOB->BSRR = A_motor_W_Pin;
            break;
        case 3U: // V进 W出
            TIM1->CCR2 = duty;
            GPIOB->BSRR = A_motor_W_Pin;
            break;
        case 4U: // V进 U出
            TIM1->CCR2 = duty;
            GPIOB->BSRR = A_motor_U_Pin;
            break;
        case 5U: // W进 U出
            TIM1->CCR3 = duty;
            GPIOB->BSRR = A_motor_U_Pin;
            break;
        case 6U: // W进 V出
            TIM1->CCR3 = duty;
            GPIOB->BSRR = A_motor_V_Pin;
            break;
        default:
            break;
    }
}

/**
 * @brief B 路 BLDC 6步换相控制
 * @param step 当前步数，范围 1~6
 * @param duty PWM 占空比计数值
 * @note  B 路按 TIM8 + PA7/PB0/PB1 同构映射，实际相序仍需实测确认。
 */
void BLDC_SetPhase_B(uint8_t step, uint16_t duty)
{
    duty = BLDC_LimitDuty(BLDC_MOTOR_B, duty);
    BLDC_AllOff_B();

    switch (step) {
        case 1U: // U进 V出
            TIM8->CCR1 = duty;
            B_motor_V_GPIO_Port->BSRR = B_motor_V_Pin;
            break;
        case 2U: // U进 W出
            TIM8->CCR1 = duty;
            B_motor_W_GPIO_Port->BSRR = B_motor_W_Pin;
            break;
        case 3U: // V进 W出
            TIM8->CCR2 = duty;
            B_motor_W_GPIO_Port->BSRR = B_motor_W_Pin;
            break;
        case 4U: // V进 U出
            TIM8->CCR2 = duty;
            B_motor_U_GPIO_Port->BSRR = B_motor_U_Pin;
            break;
        case 5U: // W进 U出
            TIM8->CCR3 = duty;
            B_motor_U_GPIO_Port->BSRR = B_motor_U_Pin;
            break;
        case 6U: // W进 V出
            TIM8->CCR3 = duty;
            B_motor_V_GPIO_Port->BSRR = B_motor_V_Pin;
            break;
        default:
            break;
    }
}

void BSP_BLDC_6Step_Init(void)
{
    // nSLEEP 有效电平和上电安全时序仍待硬件确认；本轮保留现有唤醒行为。
    HAL_GPIO_WritePin(A_SLEEP_GPIO_Port, A_SLEEP_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(B_SLEEP_GPIO_Port, B_SLEEP_Pin, GPIO_PIN_SET);

    BLDC_AllOff_A();
    BLDC_AllOff_B();

    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim8, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim8, TIM_CHANNEL_2) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim8, TIM_CHANNEL_3) != HAL_OK) {
        Error_Handler();
    }

    __HAL_TIM_MOE_ENABLE(&htim1);
    __HAL_TIM_MOE_ENABLE(&htim8);

    BLDC_Lock();
    BLDC_ResetMotor(&motor_a);
    BLDC_ResetMotor(&motor_b);
    BLDC_Unlock();
}

static void BLDC_RequestCommand(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id,
                                uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    uint16_t limited_duty = BLDC_LimitDuty(id, duty);
    uint16_t limited_period = BLDC_LimitStepPeriod(step_period_ms);

    if (motor->estop != 0U || motor->state == BLDC_STATE_ESTOP_LATCHED || motor->fault != 0U) {
        return;
    }

    motor->step_period_ms = limited_period;

    if (limited_duty == 0U) {
        motor->target_duty = 0U;
        motor->pending_duty = 0U;
        motor->pending_restart = 0U;
        motor->output_active = 0U;
        if (motor->actual_duty == 0U) {
            motor->state = BLDC_STATE_READY;
            BLDC_AllOff(id);
        } else {
            motor->state = BLDC_STATE_SOFT_STOP;
        }
        return;
    }

    if (motor->state == BLDC_STATE_READY || motor->state == BLDC_STATE_DISABLED) {
        motor->target_direction = dir;
        motor->direction = dir;
        motor->target_duty = limited_duty;
        motor->actual_duty = 0U;
        motor->pending_duty = 0U;
        motor->pending_restart = 0U;
        motor->step = 1U;
        motor->tick_ms = 0U;
        motor->output_active = 0U;
        motor->state = BLDC_STATE_STARTING;
        return;
    }

    if (motor->direction != dir) {
        motor->target_direction = dir;
        motor->pending_duty = limited_duty;
        motor->target_duty = 0U;
        motor->pending_restart = 1U;
        motor->state = BLDC_STATE_DIRECTION_CHANGE;
        return;
    }

    motor->target_direction = dir;
    motor->target_duty = limited_duty;
    if (motor->state == BLDC_STATE_SOFT_STOP || motor->actual_duty == 0U) {
        motor->state = BLDC_STATE_STARTING;
    }
}

void BSP_BLDC_6Step_StartMotorA(uint16_t duty)
{
    BSP_BLDC_6Step_SetMotorA(duty, BLDC_6STEP_DEFAULT_STEP_PERIOD_MS, BLDC_DIR_FORWARD);
}

void BSP_BLDC_6Step_StartMotorB(uint16_t duty)
{
    BSP_BLDC_6Step_SetMotorB(duty, BLDC_6STEP_DEFAULT_STEP_PERIOD_MS, BLDC_DIR_FORWARD);
}

void BSP_BLDC_6Step_SetMotorA(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    BLDC_Lock();
    BLDC_RequestCommand(&motor_a, BLDC_MOTOR_A, duty, step_period_ms, dir);
    BLDC_Unlock();
}

void BSP_BLDC_6Step_SetMotorB(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    BLDC_Lock();
    BLDC_RequestCommand(&motor_b, BLDC_MOTOR_B, duty, step_period_ms, dir);
    BLDC_Unlock();
}

static void BLDC_RequestStop(volatile BLDC_6Step_Motor_t *motor)
{
    if (motor->state == BLDC_STATE_ESTOP_LATCHED || motor->fault != 0U) {
        return;
    }

    motor->target_duty = 0U;
    motor->pending_duty = 0U;
    motor->pending_restart = 0U;
    motor->state = (motor->actual_duty == 0U) ? BLDC_STATE_READY : BLDC_STATE_SOFT_STOP;
}

void BSP_BLDC_6Step_StopMotorA(void)
{
    BLDC_Lock();
    BLDC_RequestStop(&motor_a);
    BLDC_Unlock();
}

void BSP_BLDC_6Step_StopMotorB(void)
{
    BLDC_Lock();
    BLDC_RequestStop(&motor_b);
    BLDC_Unlock();
}

void BSP_BLDC_6Step_EStop(void)
{
    BLDC_Lock();

    BLDC_AllOff_A();
    BLDC_AllOff_B();

    motor_a.actual_duty = 0U;
    motor_a.target_duty = 0U;
    motor_a.pending_duty = 0U;
    motor_a.pending_restart = 0U;
    motor_a.estop = 1U;
    motor_a.state = BLDC_STATE_ESTOP_LATCHED;
    motor_a.output_active = 0U;

    motor_b.actual_duty = 0U;
    motor_b.target_duty = 0U;
    motor_b.pending_duty = 0U;
    motor_b.pending_restart = 0U;
    motor_b.estop = 1U;
    motor_b.state = BLDC_STATE_ESTOP_LATCHED;
    motor_b.output_active = 0U;

    BLDC_Unlock();
}

void BSP_BLDC_6Step_ClearEStop(void)
{
    BLDC_Lock();

    if (motor_a.fault == 0U && motor_b.fault == 0U &&
        motor_a.actual_duty == 0U && motor_b.actual_duty == 0U &&
        motor_a.target_duty == 0U && motor_b.target_duty == 0U) {
        BLDC_AllOff_A();
        BLDC_AllOff_B();
        motor_a.estop = 0U;
        motor_b.estop = 0U;
        motor_a.state = BLDC_STATE_READY;
        motor_b.state = BLDC_STATE_READY;
        motor_a.output_active = 0U;
        motor_b.output_active = 0U;
    }

    BLDC_Unlock();
}

void BSP_BLDC_6Step_CanTimeoutStop(void)
{
    BSP_BLDC_6Step_EStop();
}

static void BLDC_CopyStatus(volatile BLDC_6Step_Motor_t *motor, BLDC_Status_t *status)
{
    if (status == 0) {
        return;
    }

    status->state = motor->state;
    status->direction = motor->direction;
    status->step = motor->step;
    status->actual_duty = motor->actual_duty;
    status->target_duty = motor->target_duty;
    status->step_period_ms = motor->step_period_ms;
    status->estop = motor->estop;
    status->fault = motor->fault;
}

void BSP_BLDC_6Step_GetStatusA(BLDC_Status_t *status)
{
    BLDC_Lock();
    BLDC_CopyStatus(&motor_a, status);
    BLDC_Unlock();
}

void BSP_BLDC_6Step_GetStatusB(BLDC_Status_t *status)
{
    BLDC_Lock();
    BLDC_CopyStatus(&motor_b, status);
    BLDC_Unlock();
}

static void BLDC_UpdateActiveDuty(BLDC_MotorId_t id, uint8_t step, uint16_t duty)
{
    duty = BLDC_LimitDuty(id, duty);

    if (id == BLDC_MOTOR_A) {
        if (step == 1U || step == 2U) {
            TIM1->CCR1 = duty;
        } else if (step == 3U || step == 4U) {
            TIM1->CCR2 = duty;
        } else if (step == 5U || step == 6U) {
            TIM1->CCR3 = duty;
        }
    } else {
        if (step == 1U || step == 2U) {
            TIM8->CCR1 = duty;
        } else if (step == 3U || step == 4U) {
            TIM8->CCR2 = duty;
        } else if (step == 5U || step == 6U) {
            TIM8->CCR3 = duty;
        }
    }
}

static void BLDC_UpdateMotor_1ms(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id)
{
    if (motor->estop != 0U || motor->fault != 0U || motor->state == BLDC_STATE_ESTOP_LATCHED) {
        BLDC_AllOff(id);
        motor->output_active = 0U;
        return;
    }

    if (motor->state == BLDC_STATE_DISABLED || motor->state == BLDC_STATE_READY) {
        return;
    }

    if (motor->state == BLDC_STATE_STARTING || motor->state == BLDC_STATE_RUNNING) {
        motor->actual_duty = BLDC_RampToward(motor->actual_duty, motor->target_duty);
        motor->state = (motor->actual_duty == motor->target_duty) ? BLDC_STATE_RUNNING : BLDC_STATE_STARTING;
    } else if (motor->state == BLDC_STATE_SOFT_STOP || motor->state == BLDC_STATE_DIRECTION_CHANGE) {
        motor->actual_duty = BLDC_RampToward(motor->actual_duty, 0U);
        if (motor->actual_duty == 0U) {
            BLDC_AllOff(id);
            motor->tick_ms = 0U;
            motor->output_active = 0U;
            if (motor->state == BLDC_STATE_DIRECTION_CHANGE && motor->pending_restart != 0U) {
                motor->direction = motor->target_direction;
                motor->target_duty = motor->pending_duty;
                motor->pending_duty = 0U;
                motor->pending_restart = 0U;
                motor->step = 1U;
                motor->output_active = 0U;
                motor->state = BLDC_STATE_STARTING;
            } else {
                motor->state = BLDC_STATE_READY;
            }
            return;
        }
    } else {
        return;
    }

    if (motor->actual_duty == 0U) {
        BLDC_AllOff(id);
        motor->output_active = 0U;
        return;
    }

    if (motor->output_active == 0U) {
        BLDC_OutputPhase(id, motor->step, motor->actual_duty);
        motor->output_active = 1U;
    } else {
        BLDC_UpdateActiveDuty(id, motor->step, motor->actual_duty);
    }

    motor->tick_ms++;
    if (motor->tick_ms >= motor->step_period_ms) {
        motor->tick_ms = 0U;
        motor->step = BLDC_NextStep(motor->step, motor->direction);
        BLDC_OutputPhase(id, motor->step, motor->actual_duty);
    }
}

void BSP_BLDC_6Step_Task_1ms(void)
{
    BLDC_UpdateMotor_1ms(&motor_a, BLDC_MOTOR_A);
    BLDC_UpdateMotor_1ms(&motor_b, BLDC_MOTOR_B);
}
