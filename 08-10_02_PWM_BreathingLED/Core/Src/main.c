/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "gpio.h"
#include "tim.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* ------------------------- 硬件映射（见原理图） ------------------------- */
/* LED_F6 接 PF6，LED 阳极经 680R 上拉到 +3.3V，阴极接 MCU：引脚输出低电平 = 点亮 */
#define LED_PORT            GPIOF
#define LED_PWM_PIN         GPIO_PIN_6        /* PF6 -> TIM10_CH1 */
#define LED_OTHER_PINS      (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | \
                             GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_7)

/* K1 = PE4（第 0 行） x PE0（第 0 列） */
#define KEY_ROW_PORT        GPIOE
#define KEY_ROW_PINS        (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6)   /* PE4 PE5 PE6 */
#define KEY_COL_PINS        (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3)
#define KEY_ROW_NUM         3U
#define KEY_COL_NUM         4U
#define KEY_K1_HANG         0U      /* K1 所在行序号 */
#define KEY_K1_LIE          0U      /* K1 所在列序号 */
#define KEY_XIAODOU_MS      20U     /* 软件消抖时间 */
#define KEY_SONGSOU_MS      1000U   /* 等待松手的最长时间 */

/* ------------------------- PWM 参数 ------------------------- */
/* TIM10 时钟 168MHz，PSC=167 -> 1MHz 计数，ARR=999 -> 1kHz PWM，共 1000 级 */
#define PWM_ZHOUQI_CNT      1000U   /* 一个 PWM 周期的计数值 = ARR + 1 */

/* ------------------------- 运行模式 ------------------------- */
#define YXMS_CHANGLIANG     0U      /* 常亮 */
#define YXMS_SHANSUO        1U      /* 闪烁 */
#define YXMS_HUXI           2U      /* 呼吸 */
#define YXMS_NUM            3U

/* ------------------------- 灯效时间参数（TIM6 节拍 1ms） ------------------------- */
#define SM_BANZHOUQI_MS     500U    /* 闪烁半周期：500ms 亮 + 500ms 灭 */
#define HX_TIAOZHENG_MS     10U     /* 呼吸每 10ms 修正一次亮度 */
#define HX_BUDONG           4U      /* 每次修正 4 级，1000/4 = 250 步 */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static volatile uint8_t  s_yxms   = YXMS_CHANGLIANG;  /* 当前运行模式 */
static volatile uint8_t  s_ajsj   = 0U;               /* 按键候选事件标志（EXTI 置位） */

static volatile uint16_t s_smjs   = 0U;               /* 闪烁计时，单位 ms */
static volatile uint8_t  s_smzt   = 0U;               /* 闪烁状态：1=亮 0=灭 */

static volatile uint16_t s_hxjs   = 0U;               /* 呼吸计时，单位 ms */
static volatile int16_t  s_hxld   = 0;                /* 呼吸亮度 0~1000 */
static volatile int8_t   s_hxfx   = 1;                /* 呼吸方向：+1 渐亮，-1 渐暗 */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void LED_SheZhiLiangDu(uint16_t ld);
static void KEY_XuanHang(uint8_t hang);
static uint8_t KEY_DuLie(void);
static void KEY_HangQuanDi(void);
static uint8_t KEY_SaoMiao(uint8_t *phang, uint8_t *plie);
static void YXMS_QieHuan(uint8_t ms);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  把“亮度”换算成 CCR1 并写入比较寄存器
  * @param  ld 期望点亮程度 0~1000（0=全灭，1000=全亮）
  * @note   LED 低电平点亮，所以 CCR1 越大，输出高电平时间越长，灯越暗，
  *         两者关系为 CCR1 = 周期值 - 亮度值。
  */
static void LED_SheZhiLiangDu(uint16_t ld)
{
    if (ld > PWM_ZHOUQI_CNT)
    {
        ld = PWM_ZHOUQI_CNT;
    }
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, (uint32_t)(PWM_ZHOUQI_CNT - ld));
}

/**
  * @brief  矩阵键盘选中某一行：该行拉低，其余行拉高
  */
static void KEY_XuanHang(uint8_t hang)
{
    KEY_ROW_PORT->BSRR = (uint32_t)KEY_ROW_PINS;                        /* 全部行置高 */
    KEY_ROW_PORT->BSRR = ((uint32_t)(GPIO_PIN_4 << hang) << 16U);       /* 选中行拉低 */
}

/**
  * @brief  读列线，返回被拉低的列号；没有键按下返回 0xFF
  */
static uint8_t KEY_DuLie(void)
{
    uint32_t idr = KEY_ROW_PORT->IDR;

    if ((idr & GPIO_PIN_0) == 0U) { return 0U; }
    if ((idr & GPIO_PIN_1) == 0U) { return 1U; }
    if ((idr & GPIO_PIN_2) == 0U) { return 2U; }
    if ((idr & GPIO_PIN_3) == 0U) { return 3U; }

    return 0xFFU;
}

/**
  * @brief  所有行拉低，空闲状态；任意按键按下都会让所在列出现下降沿，触发 EXTI
  */
static void KEY_HangQuanDi(void)
{
    KEY_ROW_PORT->BSRR = ((uint32_t)KEY_ROW_PINS << 16U);
}

/**
  * @brief  逐行扫描一次矩阵，确定按下键的行、列
  * @retval 1=有键按下，0=没有键按下
  */
static uint8_t KEY_SaoMiao(uint8_t *phang, uint8_t *plie)
{
    uint8_t hang;
    uint8_t lie;

    for (hang = 0U; hang < KEY_ROW_NUM; hang++)
    {
        KEY_XuanHang(hang);
        HAL_Delay(1U);              /* 等列线电平稳定 */
        lie = KEY_DuLie();
        if (lie != 0xFFU)
        {
            *phang = hang;
            *plie  = lie;
            return 1U;
        }
    }
    return 0U;
}

/**
  * @brief  切换运行模式，并把灯效相关变量恢复到该模式的起点
  */
static void YXMS_QieHuan(uint8_t ms)
{
    __disable_irq();                 /* 短暂关中断，避免 TIM6 中断读到“半新半旧”的状态 */

    s_smjs = 0U;
    s_smzt = 0U;
    s_hxjs = 0U;
    s_hxld = 0;
    s_hxfx = 1;

    switch (ms)
    {
        case YXMS_CHANGLIANG:
            LED_SheZhiLiangDu(PWM_ZHOUQI_CNT);      /* 100% 占空比 -> 常亮 */
            break;

        case YXMS_SHANSUO:
            s_smzt = 1U;
            LED_SheZhiLiangDu(PWM_ZHOUQI_CNT);      /* 先从“亮”开始闪烁 */
            break;

        case YXMS_HUXI:
        default:
            LED_SheZhiLiangDu(0U);                  /* 从全灭开始渐亮 */
            break;
    }

    s_yxms = ms;
    __enable_irq();
}

/**
  * @brief  外部中断回调：只记录“可能有按键按下”，不做消抖和业务处理
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if ((GPIO_Pin == GPIO_PIN_0) || (GPIO_Pin == GPIO_PIN_1) ||
        (GPIO_Pin == GPIO_PIN_2) || (GPIO_Pin == GPIO_PIN_3))
    {
        s_ajsj = 1U;
    }
}

/**
  * @brief  TIM6 更新中断回调：1ms 节拍，负责灯效的时间推进
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM6)
    {
        return;
    }

    switch (s_yxms)
    {
        case YXMS_SHANSUO:
            /* 每 500ms 翻转一次亮灭 -> 闪烁周期 1s */
            s_smjs++;
            if (s_smjs >= SM_BANZHOUQI_MS)
            {
                s_smjs = 0U;
                s_smzt = (s_smzt != 0U) ? 0U : 1U;
                LED_SheZhiLiangDu((s_smzt != 0U) ? PWM_ZHOUQI_CNT : 0U);
            }
            break;

        case YXMS_HUXI:
            /* 每 10ms 修正 4 级亮度：0 -> 1000 -> 0 循环 */
            s_hxjs++;
            if (s_hxjs >= HX_TIAOZHENG_MS)
            {
                s_hxjs = 0U;
                if (s_hxfx > 0)
                {
                    s_hxld += HX_BUDONG;
                    if (s_hxld >= (int16_t)PWM_ZHOUQI_CNT)
                    {
                        s_hxld = (int16_t)PWM_ZHOUQI_CNT;
                        s_hxfx = -1;
                    }
                }
                else
                {
                    s_hxld -= HX_BUDONG;
                    if (s_hxld <= 0)
                    {
                        s_hxld = 0;
                        s_hxfx = 1;
                    }
                }
                LED_SheZhiLiangDu((uint16_t)s_hxld);
            }
            break;

        case YXMS_CHANGLIANG:
        default:
            /* 常亮模式：CCR1 保持 0，硬件持续输出低电平，无需软件干预 */
            break;
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();

  /* USER CODE BEGIN Init */
  /* USER CODE END Init */

  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  MX_GPIO_Init();
  MX_TIM6_Init();
  MX_TIM10_Init();
  /* USER CODE BEGIN 2 */

  /* 其余 7 颗 LED 与本次灯效无关，统一输出高电平保持熄灭，避免上电全亮 */
  HAL_GPIO_WritePin(LED_PORT, LED_OTHER_PINS, GPIO_PIN_SET);

  /* 先按“全灭”装填 CCR1，再启动 PWM，避免上电瞬间闪一下 */
  LED_SheZhiLiangDu(0U);
  HAL_TIM_PWM_Start(&htim10, TIM_CHANNEL_1);
  YXMS_QieHuan(YXMS_CHANGLIANG);          /* 上电默认常亮 */

  KEY_HangQuanDi();                       /* 行线拉低，等待 K1 按下产生下降沿 */

  HAL_TIM_Base_Start_IT(&htim6);          /* 启动 1ms 灯效节拍 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      if (s_ajsj != 0U)
      {
          uint8_t  hang = 0U;
          uint8_t  lie  = 0xFFU;
          uint32_t kaishi;

          s_ajsj = 0U;
          HAL_Delay(KEY_XIAODOU_MS);      /* 主循环里软件消抖 */

          if ((KEY_SaoMiao(&hang, &lie) != 0U) &&
              (hang == KEY_K1_HANG) && (lie == KEY_K1_LIE))
          {
              /* 确认是 K1：循环切换 常亮 -> 闪烁 -> 呼吸 -> 常亮 */
              YXMS_QieHuan((uint8_t)((s_yxms + 1U) % YXMS_NUM));

              /* 等松手，避免长按反复切换 */
              KEY_HangQuanDi();
              kaishi = HAL_GetTick();
              while ((KEY_DuLie() != 0xFFU) &&
                     ((HAL_GetTick() - kaishi) < KEY_SONGSOU_MS))
              {
              }
          }

          /* 扫描过程本身可能再产生 EXTI 挂起位，统一清掉，防止误触发 */
          KEY_HangQuanDi();
          __HAL_GPIO_EXTI_CLEAR_IT(KEY_COL_PINS);
          s_ajsj = 0U;
      }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}


/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
