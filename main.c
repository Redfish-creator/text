/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 主程序入口
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * 保留所有权利。
  *
  * 本软件根据本软件组件根目录中 LICENSE 文件中的条款进行许可。
  * 如果没有附带 LICENSE 文件，则按“原样”提供。
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* 私有头文件 ---------------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
/* USER CODE END Includes */

/* 私有类型定义 ---------------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* 私有宏定义 ----------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define RX_BUFFER_SIZE 64                     // 串口接收缓冲区大小
#define PULSES_PER_MM 250                     // 每毫米对应的脉冲数（1000脉冲 = 4mm → 250脉冲/mm）
/* USER CODE END PD */

/* 私有宏 -------------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* 私有变量 ------------------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint16_t PWM_Val = 1000;                      // 当前PWM脉冲计数目标值
volatile uint8_t rxBuffer[RX_BUFFER_SIZE];    // 串口接收缓冲区
volatile uint8_t rxIndex = 0;                 // 接收缓冲区当前索引
volatile uint8_t rxComplete = 0;              // 接收完成标志
volatile uint8_t motorBusy = 0;               // 电机运行中标志（防止重复启动）
/* USER CODE END PV */

/* 私有函数原型 ---------------------------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void MoveMotor(int direction, float distance_mm);  // 移动电机函数
/* USER CODE END PFP */

/* 私有用户代码 ---------------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  应用程序入口点
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU 配置 --------------------------------------------------------*/

  /* 复位所有外设，初始化Flash接口和系统滴答定时器 */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* 配置系统时钟 */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* 初始化所有已配置的外设 */
  MX_GPIO_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  // 使能串口接收中断（每次接收1字节）
  HAL_UART_Receive_IT(&huart1, (uint8_t *)&rxBuffer[rxIndex], 1);
  
  // 可选：通过串口发送欢迎信息
  char welcome[] = "请输入命令: forward/backward <距离_mm>\r\n";
  HAL_UART_Transmit(&huart1, (uint8_t *)welcome, strlen(welcome), HAL_MAX_DELAY);
  /* USER CODE END 2 */

  /* 无限循环 */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 当接收到完整命令且电机空闲时，处理命令
    if (rxComplete && !motorBusy)
    {
      rxComplete = 0;
      rxBuffer[rxIndex] = '\0';  // 添加字符串结束符
      
      // 解析命令：forward/backward <距离>
      char cmd[10];
      float distance = 0.0f;
      if (sscanf((char *)rxBuffer, "%s %f", cmd, &distance) == 2)
      {
        if (strcmp(cmd, "forward") == 0)
        {
          MoveMotor(0, distance);  // 0 = 前进
        }
        else if (strcmp(cmd, "backward") == 0)
        {
          MoveMotor(1, distance);  // 1 = 后退
        }
        else
        {
          char err[] = "无效命令\r\n";
          HAL_UART_Transmit(&huart1, (uint8_t *)err, strlen(err), HAL_MAX_DELAY);
        }
      }
      else
      {
        char err[] = "格式错误。正确格式: forward/backward <距离_mm>\r\n";
        HAL_UART_Transmit(&huart1, (uint8_t *)err, strlen(err), HAL_MAX_DELAY);
      }
      
      // 重置索引，重新开启中断接收
      rxIndex = 0;
      HAL_UART_Receive_IT(&huart1, (uint8_t *)&rxBuffer[rxIndex], 1);
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief  系统时钟配置
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** 根据 RCC_OscInitTypeDef 结构中的参数初始化 RCC 振荡器
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** 初始化 CPU、AHB 和 APB 总线时钟
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
  * @brief  控制步进电机移动指定距离
  * @param  direction: 方向，0=前进（RESET），1=后退（SET）
  * @param  distance_mm: 移动距离（毫米）
  * @retval None
  */
void MoveMotor(int direction, float distance_mm)
{
  if (distance_mm <= 0.0f) return;  // 距离无效，直接返回
  
  // 设置方向引脚：GPIOA_PIN_2
  // SET = 后退，RESET = 前进
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, direction ? GPIO_PIN_SET : GPIO_PIN_RESET);
  
  // 计算所需脉冲数
  PWM_Val = (uint16_t)(distance_mm * PULSES_PER_MM);
  
  // 设置电机忙标志
  motorBusy = 1;
  
  // 启动PWM中断模式
  HAL_TIM_PWM_Start_IT(&htim2, TIM_CHANNEL_1);
}

/**
  * @brief  PWM脉冲完成回调函数（每次发出一个脉冲时触发）
  * @param  htim: 定时器句柄
  * @retval None
  */
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
  static uint16_t cnt = 0;
  cnt++;
  if (cnt >= PWM_Val)  // 达到目标脉冲数
  {
    cnt = 0;
    HAL_TIM_PWM_Stop_IT(&htim2, TIM_CHANNEL_1);  // 停止PWM
    motorBusy = 0;  // 清除忙标志
    
    // 可选：通过串口发送完成提示
    char done[] = "移动完成\r\n";
    HAL_UART_Transmit(&huart1, (uint8_t *)done, strlen(done), HAL_MAX_DELAY);
  }
}

/**
  * @brief  串口接收完成回调函数（每次接收一个字节）
  * @param  huart: UART句柄
  * @retval None
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    // 检查是否接收到回车或换行（命令结束）
    if (rxBuffer[rxIndex] == '\n' || rxBuffer[rxIndex] == '\r')
    {
      rxComplete = 1;  // 标记接收完成
    }
    else
    {
      rxIndex++;
      if (rxIndex >= RX_BUFFER_SIZE - 1)
      {
        rxIndex = 0;  // 防止缓冲区溢出
      }
      // 继续接收下一个字节
      HAL_UART_Receive_IT(&huart1, (uint8_t *)&rxBuffer[rxIndex], 1);
    }
  }
}
/* USER CODE END 4 */

/**
  * @brief  错误处理函数
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* 用户可在此添加报告HAL错误状态的实现 */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  报告 assert_param 错误发生的源文件名和行号
  * @param  file: 源文件名指针
  * @param  line: 错误发生的行号
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* 用户可在此添加报告文件名和行号的实现，例如：
     printf("参数错误: 文件 %s 第 %d 行\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */