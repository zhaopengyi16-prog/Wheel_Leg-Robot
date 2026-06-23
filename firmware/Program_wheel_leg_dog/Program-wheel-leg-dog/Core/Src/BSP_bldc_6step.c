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

/**
 * @brief  进入BLDC状态临界区
 * @note   状态变量会被主循环接口和TIM6中断同时访问，这里短暂关闭TIM6中断保护一致性。
 */
static void BLDC_Lock(void)
{
    HAL_NVIC_DisableIRQ(TIM6_DAC_IRQn);
}

/**
 * @brief  退出BLDC状态临界区
 * @note   与BLDC_Lock()成对使用，恢复TIM6中断调度。
 */
static void BLDC_Unlock(void)
{
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
}

/**
 * @brief  返回两个uint16_t数值中的较小值
 * @param  a 第一个比较值
 * @param  b 第二个比较值
 * @retval 较小的uint16_t值
 */
static uint16_t BLDC_MinU16(uint16_t a, uint16_t b)
{
    return (a < b) ? a : b;
}

/**
 * @brief  获取指定电机当前允许的最大PWM duty
 * @param  id 电机编号，A路读取TIM1 ARR，B路读取TIM8 ARR
 * @retval 经过TIM ARR和BLDC_6STEP_SAFE_DUTY_MAX共同限制后的最大duty
 * @note   该值是软件限幅，不代表已确认的实机安全占空比。
 */
static uint16_t BLDC_GetPwmMax(BLDC_MotorId_t id)
{
    uint16_t arr = (id == BLDC_MOTOR_A) ? (uint16_t)__HAL_TIM_GET_AUTORELOAD(&htim1)
                                        : (uint16_t)__HAL_TIM_GET_AUTORELOAD(&htim8);
    return BLDC_MinU16(arr, (uint16_t)BLDC_6STEP_SAFE_DUTY_MAX);
}

/**
 * @brief  对输入duty做软件限幅
 * @param  id 电机编号
 * @param  duty 请求的PWM duty计数值
 * @retval 限幅后的PWM duty计数值
 */
static uint16_t BLDC_LimitDuty(BLDC_MotorId_t id, uint16_t duty)
{
    uint16_t pwm_max = BLDC_GetPwmMax(id);
    return (duty > pwm_max) ? pwm_max : duty;
}

/**
 * @brief  对换相周期做最小值限制
 * @param  step_period_ms 请求的每步换相间隔，单位ms
 * @retval 限幅后的换相间隔，最小为BLDC_6STEP_MIN_STEP_PERIOD_MS
 */
static uint16_t BLDC_LimitStepPeriod(uint16_t step_period_ms)
{
    return (step_period_ms < BLDC_6STEP_MIN_STEP_PERIOD_MS) ? BLDC_6STEP_MIN_STEP_PERIOD_MS : step_period_ms;
}

/**
 * @brief  将实际duty按斜坡步长逼近目标duty
 * @param  actual 当前实际duty
 * @param  target 目标duty
 * @retval 下一次状态机应使用的实际duty
 * @note   用于软启动、软停止和方向切换前的降占空比过程。
 */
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

/**
 * @brief  按方向计算下一个六步换相步号
 * @param  step 当前步号，范围1~6
 * @param  dir 当前目标方向
 * @retval 下一个步号，仍保持在1~6范围内循环
 */
static uint8_t BLDC_NextStep(uint8_t step, BLDC_Direction_t dir)
{
    if (dir == BLDC_DIR_REVERSE) {
        return (step <= 1U) ? 6U : (uint8_t)(step - 1U);
    }

    step++;
    return (step > 6U) ? 1U : step;
}

/**
 * @brief  按电机编号输出指定六步相位
 * @param  id 电机编号
 * @param  step 六步换相步号，范围1~6
 * @param  duty PWM duty计数值
 * @note   A路调用TIM1换相表，B路调用TIM8换相表。
 */
static void BLDC_OutputPhase(BLDC_MotorId_t id, uint8_t step, uint16_t duty)
{
    if (id == BLDC_MOTOR_A) {
        BLDC_SetPhase_A(step, duty);
    } else {
        BLDC_SetPhase_B(step, duty);
    }
}

/**
 * @brief  按电机编号关闭对应电机全部输出
 * @param  id 电机编号
 * @note   关断动作会清零三路CCR，并拉低对应低侧GPIO。
 */
static void BLDC_AllOff(BLDC_MotorId_t id)
{
    if (id == BLDC_MOTOR_A) {
        BLDC_AllOff_A();
    } else {
        BLDC_AllOff_B();
    }
}

/**
 * @brief  复位单路BLDC内部状态机
 * @param  motor 指向待复位的电机状态结构
 * @note   复位后进入READY状态，默认正转、duty为0、输出未激活。
 */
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

/**
 * @brief  初始化双路BLDC六步换相输出
 * @note   启动TIM1/TIM8三路主PWM，唤醒A/B驱动并复位内部状态；TIM6中断由main.c单独启动。
 */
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

/**
 * @brief  接收并整理单路电机的新开环六步命令
 * @param  motor 指向对应电机内部状态
 * @param  id 电机编号，用于选择TIM和限幅来源
 * @param  duty 目标PWM duty计数值，0表示请求软停止
 * @param  step_period_ms 每步换相间隔，单位ms
 * @param  dir 目标方向
 * @note   状态机入口：READY/DISABLED直接软启动；运行中同向只更新目标；运行中反向先进入DIRECTION_CHANGE降到0再重启。
 */
static void BLDC_RequestCommand(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id,
                                uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    uint16_t limited_duty = BLDC_LimitDuty(id, duty);
    uint16_t limited_period = BLDC_LimitStepPeriod(step_period_ms);

    if (motor->estop != 0U || motor->state == BLDC_STATE_ESTOP_LATCHED || motor->fault != 0U) {
        return;
    }

    motor->step_period_ms = limited_period;

    // duty为0时不立即切相，先让TIM6状态机按斜坡软停止，实际duty归零后再全关断。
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

    // READY/DISABLED收到有效命令后从step 1重新启动，actual_duty从0按斜坡上升。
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

    // 运行中收到反方向命令时，先保存待启动duty，进入方向切换状态软降到0。
    if (motor->direction != dir) {
        motor->target_direction = dir;
        motor->pending_duty = limited_duty;
        motor->target_duty = 0U;
        motor->pending_restart = 1U;
        motor->state = BLDC_STATE_DIRECTION_CHANGE;
        return;
    }

    // 同方向运行时只更新目标duty和目标方向，TIM6状态机继续平滑逼近。
    motor->target_direction = dir;
    motor->target_duty = limited_duty;
    if (motor->state == BLDC_STATE_SOFT_STOP || motor->actual_duty == 0U) {
        motor->state = BLDC_STATE_STARTING;
    }
}

/**
 * @brief  兼容接口：启动A路电机
 * @param  duty PWM duty计数值
 * @note   使用默认换相周期和正转方向。
 */
void BSP_BLDC_6Step_StartMotorA(uint16_t duty)
{
    BSP_BLDC_6Step_SetMotorA(duty, BLDC_6STEP_DEFAULT_STEP_PERIOD_MS, BLDC_DIR_FORWARD);
}

/**
 * @brief  兼容接口：启动B路电机
 * @param  duty PWM duty计数值
 * @note   使用默认换相周期和正转方向。
 */
void BSP_BLDC_6Step_StartMotorB(uint16_t duty)
{
    BSP_BLDC_6Step_SetMotorB(duty, BLDC_6STEP_DEFAULT_STEP_PERIOD_MS, BLDC_DIR_FORWARD);
}

/**
 * @brief  更新A路电机六步开环命令
 * @param  duty PWM duty计数值，0表示请求软停止
 * @param  step_period_ms 每步换相间隔，单位ms
 * @param  dir 目标方向
 */
void BSP_BLDC_6Step_SetMotorA(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    BLDC_Lock();
    BLDC_RequestCommand(&motor_a, BLDC_MOTOR_A, duty, step_period_ms, dir);
    BLDC_Unlock();
}

/**
 * @brief  更新B路电机六步开环命令
 * @param  duty PWM duty计数值，0表示请求软停止
 * @param  step_period_ms 每步换相间隔，单位ms
 * @param  dir 目标方向
 */
void BSP_BLDC_6Step_SetMotorB(uint16_t duty, uint16_t step_period_ms, BLDC_Direction_t dir)
{
    BLDC_Lock();
    BLDC_RequestCommand(&motor_b, BLDC_MOTOR_B, duty, step_period_ms, dir);
    BLDC_Unlock();
}

/**
 * @brief  请求单路电机软停止
 * @param  motor 指向对应电机内部状态
 * @note   如果存在急停锁存或故障，不覆盖其状态；否则目标duty置0，由TIM6状态机完成软停止。
 */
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

/**
 * @brief  请求A路电机软停止
 */
void BSP_BLDC_6Step_StopMotorA(void)
{
    BLDC_Lock();
    BLDC_RequestStop(&motor_a);
    BLDC_Unlock();
}

/**
 * @brief  请求B路电机软停止
 */
void BSP_BLDC_6Step_StopMotorB(void)
{
    BLDC_Lock();
    BLDC_RequestStop(&motor_b);
    BLDC_Unlock();
}

/**
 * @brief  双路BLDC全局急停锁存
 * @note   立即关断A/B全部PWM和低侧GPIO，并将两路状态置为ESTOP_LATCHED。
 */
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

/**
 * @brief  清除双路BLDC急停锁存
 * @note   只有两路无故障且实际/目标duty均为0时才恢复READY，避免带命令直接恢复输出。
 */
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

/**
 * @brief  CAN通信超时停机入口
 * @note   当前策略为急停锁存；后续若改为软停需先确认安全策略。
 */
void BSP_BLDC_6Step_CanTimeoutStop(void)
{
    BSP_BLDC_6Step_EStop();
}

/**
 * @brief  拷贝单路BLDC状态快照
 * @param  motor 指向内部状态
 * @param  status 指向对外状态结构
 */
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

/**
 * @brief  读取A路BLDC状态快照
 * @param  status 输出状态结构指针
 */
void BSP_BLDC_6Step_GetStatusA(BLDC_Status_t *status)
{
    BLDC_Lock();
    BLDC_CopyStatus(&motor_a, status);
    BLDC_Unlock();
}

/**
 * @brief  读取B路BLDC状态快照
 * @param  status 输出状态结构指针
 */
void BSP_BLDC_6Step_GetStatusB(BLDC_Status_t *status)
{
    BLDC_Lock();
    BLDC_CopyStatus(&motor_b, status);
    BLDC_Unlock();
}

/**
 * @brief  只更新当前导通高侧相的PWM duty
 * @param  id 电机编号
 * @param  step 当前六步换相步号
 * @param  duty 新的PWM duty计数值
 * @note   换相步未到期时只改CCR，不重新写GPIO，减少无意义的全关断/重开动作。
 */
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

/**
 * @brief  单路BLDC 1ms状态机更新
 * @param  motor 指向对应电机内部状态
 * @param  id 电机编号
 * @note   由TIM6 1ms Tick间接调用；只做轻量状态机、duty斜坡和到期换相。
 */
static void BLDC_UpdateMotor_1ms(volatile BLDC_6Step_Motor_t *motor, BLDC_MotorId_t id)
{
    // 急停或故障状态最高优先级：立即保持全关断，不继续执行软启动/换相逻辑。
    if (motor->estop != 0U || motor->fault != 0U || motor->state == BLDC_STATE_ESTOP_LATCHED) {
        BLDC_AllOff(id);
        motor->output_active = 0U;
        return;
    }

    // DISABLED/READY代表当前无有效输出命令，保持现有全关断状态。
    if (motor->state == BLDC_STATE_DISABLED || motor->state == BLDC_STATE_READY) {
        return;
    }

    // STARTING/RUNNING：actual_duty按斜坡逼近target_duty，达到目标后进入RUNNING。
    if (motor->state == BLDC_STATE_STARTING || motor->state == BLDC_STATE_RUNNING) {
        motor->actual_duty = BLDC_RampToward(motor->actual_duty, motor->target_duty);
        motor->state = (motor->actual_duty == motor->target_duty) ? BLDC_STATE_RUNNING : BLDC_STATE_STARTING;
    } else if (motor->state == BLDC_STATE_SOFT_STOP || motor->state == BLDC_STATE_DIRECTION_CHANGE) {
        // SOFT_STOP/DIRECTION_CHANGE：先把actual_duty软降到0，避免带占空比直接换向。
        motor->actual_duty = BLDC_RampToward(motor->actual_duty, 0U);
        if (motor->actual_duty == 0U) {
            BLDC_AllOff(id);
            motor->tick_ms = 0U;
            motor->output_active = 0U;
            if (motor->state == BLDC_STATE_DIRECTION_CHANGE && motor->pending_restart != 0U) {
                // 方向切换完成后，装载挂起命令，从step 1重新软启动。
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

    // actual_duty为0时不输出换相表，确保软停结束后保持全关断。
    if (motor->actual_duty == 0U) {
        BLDC_AllOff(id);
        motor->output_active = 0U;
        return;
    }

    // 第一次有有效duty时写完整六步表；后续在同一步内只刷新CCR占空比。
    if (motor->output_active == 0U) {
        BLDC_OutputPhase(id, motor->step, motor->actual_duty);
        motor->output_active = 1U;
    } else {
        BLDC_UpdateActiveDuty(id, motor->step, motor->actual_duty);
    }

    // step_period_ms到期后推进到下一个六步换相步，并重写PWM/GPIO相位。
    motor->tick_ms++;
    if (motor->tick_ms >= motor->step_period_ms) {
        motor->tick_ms = 0U;
        motor->step = BLDC_NextStep(motor->step, motor->direction);
        BLDC_OutputPhase(id, motor->step, motor->actual_duty);
    }
}

/**
 * @brief  双路BLDC 1ms调度任务
 * @note   由TIM6中断调用，内部只调度A/B两路状态机，不执行CAN、舵机、编码器或阻塞等待。
 */
void BSP_BLDC_6Step_Task_1ms(void)
{
    BLDC_UpdateMotor_1ms(&motor_a, BLDC_MOTOR_A);
    BLDC_UpdateMotor_1ms(&motor_b, BLDC_MOTOR_B);
}
