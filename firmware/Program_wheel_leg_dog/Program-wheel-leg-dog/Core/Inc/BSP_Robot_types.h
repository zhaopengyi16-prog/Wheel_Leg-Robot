/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : BSP_Robot_types.h
  * @brief          : 全局数据块定义区域
  ******************************************************************************
  * @attention
  *
  *
  *
  *
  ******************************************************************************
  */
#ifndef __BSP_ROBOT_TYPES_H__
#define __BSP_ROBOT_TYPES_H__

#ifdef __cplusplus 
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/

#include "main.h" 

/* 下行 BLDC Mode 定义 */
#define FD_CAN_BLDC_MODE_STOP      0U  /*!< 停止/空闲 */
#define FD_CAN_BLDC_MODE_OPEN_LOOP 1U  /*!< 开环六步换相 */
#define FD_CAN_BLDC_MODE_ESTOP     3U  /*!< 急停锁存 */

/* 下行 BLDC Flags 定义 */
#define FD_CAN_BLDC_FLAG_ENABLE      0x01U /*!< bit0: 使能运行 */
#define FD_CAN_BLDC_FLAG_REVERSE     0x02U /*!< bit1: 反向 */
#define FD_CAN_BLDC_FLAG_CLEAR_ESTOP 0x04U /*!< bit2: 清除急停锁存 */


/*****************上行数据块区域*************************/

 #pragma pack (push,1) /*!<强制字节对齐>*/ 
 
/** @defgroup 无刷电机状态块 
  * @{
  */

typedef struct  /*!<电机状态数据块，供占用16字节>*/ 
{
  uint8_t Mode;               /*!<电机当前模式 1*/ 
  uint8_t Occupy_byte[1];     /*!<占位字节 1*/ 
  float Actual_Angle;         /*!<当前角度 4*/ 
  float Actual_speed;         /*!<当前速度 4*/
  float Actual_current;       /*!<当前电流 4*/
  uint8_t Reserve[2];         /*!<预留位 2*/

}FD_CAN_BLDC_Status_t; 

/** 
  * @}
  */
 /** @defgroup 舵机状态块 
  * @{
  */

typedef struct  /*!<舵机状态数据块，供占用8字节>*/
{
    uint8_t  Servo_ID;       /*!<舵机ID>*/ 
    uint8_t  Error_Code;     /*!<错误码*/ 
    int16_t  Present_Pos;    /*!<当前位置*/ 
    int16_t  Present_Speed;  /*!<当前速度*/ 
    int16_t  Present_Load;   /*!<当前负载*/ 
}FD_CAN_SERVO_Status_t; 


/** 
  * @}
  */


  /** @defgroup 总体上行状态块 
  * @{
  */

typedef struct  /*!<上行数据包，64字节>*/ 
{
  uint8_t Mode;                 /*!<整板指令1*/
  uint8_t Occupy_byte[1];       /*!<占位字节 1-3*/
  FD_CAN_BLDC_Status_t Motor1;  /*!<第一个电机数据块16*/
  FD_CAN_BLDC_Status_t Motor2;  /*!<第二个电机数据块16*/
  FD_CAN_SERVO_Status_t Servo1; /*!<第一个舵机数据块8*/
  FD_CAN_SERVO_Status_t Servo2; /*!<第二个舵机数据块8*/
  uint8_t Error_code;           /*!<故障码>1*/
  uint8_t CRC_code;             /*!<CRC>1*/
  uint8_t Reserve[12];          /*!<Reserve>18*/
  
}FDCAN_Data_TX_Buf_t;


/** 
  * @}
  */
/*****************下行数据块区域*************************/

/** @defgroup 无刷电机指令块
  * @{
  */

typedef struct  /*!<电机指令数据块，供占用16字节>*/
{
  uint8_t Mode;               /*!<电机指令模式：0停止，1开环六步，3急停 1*/
  uint8_t Flags;              /*!<bit0使能，bit1反向，bit2清急停，其余待确认 1*/
  uint16_t Duty;              /*!<PWM duty计数值 2*/
  uint16_t Step_Period_ms;    /*!<每推进一个六步换相步的间隔，单位ms 2*/
  uint16_t Limit;             /*!<预留限幅参数，当前应用层不使用 2*/
  float Target;               /*!<后续速度/位置/力矩目标预留，当前不作为闭环事实 4*/
  float Param;                /*!<后续调参或前馈参数预留，当前不作为闭环事实 4*/

}FD_CAN_BLDC_cmd_t;

  /** @defgroup 舵机指令数据块 
  * @{
  */
 typedef struct 
 {
    uint8_t  ID;            /*!<舵机ID>*/
    uint8_t  Accel;         /*!<加速度 (寄存器 0x29)*/ 
    int16_t  Target_Pos;    /*!<目标位置 (寄存器 0x2A)*/ 
    uint16_t Running_Time;  /*!<运行时间 (寄存器 0x2E)*/ 
    uint16_t Running_Speed; /*!<运行速度 (寄存器 0x2C)*/ 
    uint8_t  Mode;          /*!<运行模式 (0x21)*/ 
    uint8_t  Reserved;     /*!<补位，凑成 10 字节偶数对齐*/ 
 }BSP_Servo_Cmd_t;
 

  /** @defgroup 总体下行状态块
  * @{
  */

typedef struct  /*!<下行数据包，64字节>*/
{
  uint8_t Mode;                 /*!<整板指令1*/
  uint8_t Occupy_byte[1];       /*!<占位字节 1-3*/
  FD_CAN_BLDC_cmd_t Motor1;     /*!<第一个电机数据块16*/
  FD_CAN_BLDC_cmd_t Motor2;     /*!<第二个电机数据块16*/
  BSP_Servo_Cmd_t Servo1;       /*!<第一个舵机数据块10*/
  BSP_Servo_Cmd_t Servo2;       /*!<第二个舵机数据块10*/
  uint8_t Error_code;           /*!<故障码>1*/
  uint8_t CRC_code;             /*!<CRC>1*/
  uint8_t Reserve[8];           /*!<Reserve>18*/
  
}FDCAN_Data_RX_Buf_t;

/** 
  * @}
  */

/** 
  * @}
  */

#pragma pack(pop)

typedef char FD_CAN_BLDC_cmd_t_size_must_be_16[(sizeof(FD_CAN_BLDC_cmd_t) == 16U) ? 1 : -1];
typedef char FDCAN_Data_RX_Buf_t_size_must_be_64[(sizeof(FDCAN_Data_RX_Buf_t) == 64U) ? 1 : -1];


#ifdef __cplusplus
}
#endif

#endif 
