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
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "lcd.h"
#include "dht11.h"
#include "shi_zhong.h"
#include "shijian_tongbu.h"
#include "shu_ma_guan.h"
#include "xiaoxi.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint8_t gb_dao1s = 0;      /* 1 秒到标志：TIM6 中断置 1，主循环用完清零 */

static uint8_t sd_zheng = 0;        /* 湿度整数部分（%RH） */
static uint8_t sd_xiao = 0;         /* 湿度小数部分 */
static uint8_t wd_zheng = 0;        /* 温度整数部分（℃） */
static uint8_t wd_xiao = 0;         /* 温度小数部分 */
static uint8_t dht_zhuangtai = 0;   /* DHT11 读取状态：1 = 成功，0 = 失败 */
static uint8_t dht_ma = 0;          /* DHT11 失败时的错误码：1/2/3，对应 ERR 帧 */
static uint32_t xx_xuhao = 0;       /* ENV 帧递增序号，上位机用来判断有没有新样本 */
static uint8_t js_2s = 0;           /* 2 秒计数，控制 DHT11 采样间隔 */
static uint8_t shang_ri = 0;        /* 上次显示的日，用于判断跨天 */
static uint8_t shang_yue = 0;       /* 上次显示的月，用于判断跨天 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM6_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  /* ---------- 1. 液晶初始化：先配 FSMC，再写 ILI9341 寄存器 ---------- */
  LCD_Init();

  /* ---------- 1.1 数码管初始化：FSMC Bank3(NE3) + TIM7 1ms 扫描 ---------- */
  SMG_ChuShi();
  SMG_XianShiShiJian(0U, 0U, 0U);

  /* ---------- 2. 画一次性静态界面（白底、蓝区、标题、绿色时间条） ---------- */
  UI_HuaJingTai();

  /* ---------- 3. DHT11 初始化（内部延时 1 秒，符合手册上电要求） ---------- */
  DHT11_Init();

  /* ---------- 4. 初始时间：自动取编译时刻（= 电脑当前时间） ----------
     烧录脚本会先强制重编本文件，所以每次烧进去的时间就是当时电脑的时间。
     若要改成固定时间，换成下面这行并填好年月日时分秒：
     SZ_SheZhi(2026U, 11U, 28U, 10U, 10U, 0U);                        */
  SZ_SheZhiBianYiShiJian();
  SJTB_ChuShi();                                  /* 清空串口校时缓冲 */
  shang_ri  = sz_ri;
  shang_yue = sz_yue;

  UI_HuaRiQi();                                   /* 日期 + 星期 */
  UI_HuaShiJian();                                /* 大号时间 */

  /* ---------- 5. 首次读温湿度并刷新 ---------- */
  SMG_ZanTing();                                  /* 读单总线期间停扫描，保护微秒时序 */
  dht_ma = DHT11_DuQu(&sd_zheng, &sd_xiao, &wd_zheng, &wd_xiao);
  if (dht_ma == 0U)
  {
    dht_zhuangtai = 1U;
  }
  SMG_HuiFu();
  UI_HuaHuanJing(sd_zheng, sd_xiao, wd_zheng, wd_xiao);
  UI_HuaZhuangTai(dht_zhuangtai);

  /* ---------- 6. 启动 TIM6：84MHz ÷ 8400 ÷ 10000 = 1 秒中断一次 ---------- */
  HAL_TIM_Base_Start_IT(&htim6);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* 每次都嗅一下串口：网关会把 SETTIME 命令发过来，收到就改时间并回执 */
    {
      uint16_t nian_xin;
      uint8_t  yue_xin, ri_xin, shi_xin, fen_xin, miao_xin;
      uint32_t xuhao_xin = 0U;
      char     sj[32];

      SJTB_LunXun();
      if (SJTB_QuXinShiJian(&nian_xin, &yue_xin, &ri_xin,
                            &shi_xin, &fen_xin, &miao_xin, &xuhao_xin) != 0U)
      {
        /* 合法性二次确认：日不能超过当月天数（2 月 30 日这类要回 FAIL） */
        if ((ri_xin >= 1U) && (ri_xin <= SZ_YueTian(nian_xin, yue_xin)))
        {
          SZ_SheZhi(nian_xin, yue_xin, ri_xin, shi_xin, fen_xin, miao_xin);
          shang_ri  = sz_ri;                 /* 同步“上次显示”，避免重复重画 */
          shang_yue = sz_yue;
          UI_HuaRiQi();
          UI_HuaShiJian();
          SMG_XianShiShiJian(sz_shi, sz_fen, sz_miao);

          /* 回执 + 把改完后的开发板时间报回去，网关凭这两帧才能确认校时成功 */
          (void)snprintf(sj, sizeof(sj), "%04u-%02u-%02u %02u:%02u:%02u",
                         (unsigned int)sz_nian, (unsigned int)sz_yue, (unsigned int)sz_ri,
                         (unsigned int)sz_shi, (unsigned int)sz_fen, (unsigned int)sz_miao);
          XX_FaACK("SETTIME", "OK", xuhao_xin);
          XX_FaTIME(sj, xuhao_xin);
        }
        else
        {
          XX_FaACK("SETTIME", "FAIL:RANGE", xuhao_xin);
        }
      }
    }

    if (gb_dao1s != 0U)                     /* 每秒进来一次 */
    {
      gb_dao1s = 0U;

      SZ_Zou();                             /* 软件时钟 +1 秒（含进位和星期更新） */
      UI_HuaShiJian();                      /* 刷新大号时间 */
      SMG_XianShiShiJian(sz_shi, sz_fen, sz_miao);   /* 数码管跟着走秒 */

      if ((sz_ri != shang_ri) || (sz_yue != shang_yue))   /* 跨天则重画日期 */
      {
        shang_ri  = sz_ri;
        shang_yue = sz_yue;
        UI_HuaRiQi();
      }

      js_2s++;
      if (js_2s >= 2U)                      /* 每 2 秒读一次 DHT11（采样间隔 ≥1 秒） */
      {
        char sj[32];

        js_2s = 0U;
        SMG_ZanTing();                      /* 同样先停扫描，读完再恢复 */
        dht_ma = DHT11_DuQu(&sd_zheng, &sd_xiao, &wd_zheng, &wd_xiao);
        dht_zhuangtai = (dht_ma == 0U) ? 1U : 0U;
        SMG_HuiFu();
        UI_HuaHuanJing(sd_zheng, sd_xiao, wd_zheng, wd_xiao);
        UI_HuaZhuangTai(dht_zhuangtai);

        /* ---------- 每 2 秒一帧 ENV，与采样同周期 ---------- */
        (void)snprintf(sj, sizeof(sj), "%04u-%02u-%02u %02u:%02u:%02u",
                       (unsigned int)sz_nian, (unsigned int)sz_yue, (unsigned int)sz_ri,
                       (unsigned int)sz_shi, (unsigned int)sz_fen, (unsigned int)sz_miao);

        xx_xuhao++;
        XX_FaENV(xx_xuhao, sj, wd_zheng, wd_xiao, sd_zheng, sd_xiao,
                 dht_zhuangtai, dht_ma);

        if (dht_zhuangtai == 0U)           /* 失败另外补一条事件帧，方便上位机记录 */
        {
          XX_FaERR(dht_ma, (dht_ma == 1U) ? "DHT11_NO_ACK" :
                          (dht_ma == 2U) ? "DHT11_TIMING" : "DHT11_CHECKSUM");
        }
      }
    }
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
/**
  * @brief  TIM6 更新中断回调：每 1 秒只置一个标志，具体工作在 main 里做
  * @note   中断里不做耗时操作，避免影响 DHT11 的软件时序
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    gb_dao1s = 1U;
  }
}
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
