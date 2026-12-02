/**
  ******************************************************************************
  * @file    dht11.c
  * @brief   DHT11 温湿度传感器驱动（PC13 单总线、软件时序）
  * @note    时序全部靠 DWT 周期计数器做微秒延时，比 for 循环空转稳定
  ******************************************************************************
  */
#include "dht11.h"

/* --------------------------------------------------------------------------
 * 一、微秒级延时（DWT 周期计数器）
 * -------------------------------------------------------------------------- */
static void DHT11_YanShiUs(uint32_t us)
{
    uint32_t qishi = DWT->CYCCNT;                       /* 起始计数值 */
    uint32_t xuyao = us * (SystemCoreClock / 1000000U); /* 需要的周期数 */

    while ((DWT->CYCCNT - qishi) < xuyao)
    {
        /* 空转等待，计数溢出也不影响结果（无符号减法） */
    }
}

/* --------------------------------------------------------------------------
 * 二、数据线方向切换
 * -------------------------------------------------------------------------- */
static void DHT11_SheChengShuChu(void)
{
    GPIO_InitTypeDef jg = {0};

    jg.Pin  = DHT11_J;
    jg.Mode = GPIO_MODE_OUTPUT_PP;
    jg.Pull = GPIO_NOPULL;
    jg.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DHT11_DK, &jg);
}

static void DHT11_SheChengShuRu(void)
{
    GPIO_InitTypeDef jg = {0};

    jg.Pin  = DHT11_J;
    jg.Mode = GPIO_MODE_INPUT;
    jg.Pull = GPIO_NOPULL;               /* 板上已有 4.7K 上拉，这里不再开内部上拉 */
    HAL_GPIO_Init(DHT11_DK, &jg);
}

/* --------------------------------------------------------------------------
 * 三、等待数据线到指定电平（带超时，防止传感器没接时死等）
 * -------------------------------------------------------------------------- */
static uint8_t DHT11_DengDai(uint8_t dianping, uint16_t cs_us)
{
    uint32_t qishi = DWT->CYCCNT;
    uint32_t zuida = (uint32_t)cs_us * (SystemCoreClock / 1000000U);

    while ((DWT->CYCCNT - qishi) < zuida)
    {
        uint8_t xianzai;

        xianzai = (HAL_GPIO_ReadPin(DHT11_DK, DHT11_J) == GPIO_PIN_SET) ? 1U : 0U;
        if (xianzai == dianping)
        {
            return 0;                    /* 已经到达目标电平 */
        }
    }
    return 1;                            /* 超时 */
}

/* --------------------------------------------------------------------------
 * 四、对外接口
 * -------------------------------------------------------------------------- */
/**
  * @brief  初始化：打开 DWT 计数器、配置 PC13 为输出并拉高、等待上电稳定
  * @note   DHT11 手册要求上电后至少 1 秒才能读取
  */
uint8_t DHT11_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;   /* 使能跟踪单元 */
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;             /* 开始计数 */

    __HAL_RCC_GPIOC_CLK_ENABLE();
    DHT11_SheChengShuChu();
    HAL_GPIO_WritePin(DHT11_DK, DHT11_J, GPIO_PIN_SET);
    HAL_Delay(1000);

    return 0;
}

/**
  * @brief  读一次温湿度（DHT11 采样间隔应 ≥1 秒）
  * @param  sd_z：湿度整数部分（%RH）
  * @param  sd_x：湿度小数部分
  * @param  wd_z：温度整数部分（℃）
  * @param  wd_x：温度小数部分
  * @retval 0 成功；1 无响应；2 读取中断；3 校验错误
  */
uint8_t DHT11_DuQu(uint8_t *sd_z, uint8_t *sd_x,
                   uint8_t *wd_z, uint8_t *wd_x)
{
    uint8_t sj[5] = {0, 0, 0, 0, 0};      /* 湿度整数、湿度小数、温度整数、温度小数、校验和 */
    uint8_t i, jg = 0;                   /* jg：结果标志 */

    /* 1. 主机发起始信号：拉低总线 ≥18ms，然后释放 */
    DHT11_SheChengShuChu();
    HAL_GPIO_WritePin(DHT11_DK, DHT11_J, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(DHT11_DK, DHT11_J, GPIO_PIN_SET);
    DHT11_YanShiUs(30);                  /* 释放 20~40us */
    DHT11_SheChengShuRu();

    /* 2. 等 DHT11 应答：约 80us 低电平 + 80us 高电平 */
    if (DHT11_DengDai(0, 120) != 0) return 1;
    if (DHT11_DengDai(1, 120) != 0) return 1;
    if (DHT11_DengDai(0, 120) != 0) return 1;

    /* 3. 连续读 40 位数据，高位在前 */
    for (i = 0; i < 40U; i++)
    {
        if (DHT11_DengDai(1, 120) != 0)  /* 每一位先有 50us 低电平 */
        {
            jg = 2;
            break;
        }
        DHT11_YanShiUs(40);              /* 40us 后仍为高 → 该位是 1 */
        sj[i / 8U] <<= 1;
        if (HAL_GPIO_ReadPin(DHT11_DK, DHT11_J) == GPIO_PIN_SET)
        {
            sj[i / 8U] |= 0x01U;
        }
        DHT11_DengDai(0, 120);           /* 等本位高电平结束 */
    }
    if (jg != 0)
    {
        return jg;
    }

    /* 4. 校验：前 4 字节之和的低 8 位等于第 5 字节 */
    if ((uint8_t)(sj[0] + sj[1] + sj[2] + sj[3]) != sj[4])
    {
        return 3;
    }

    *sd_z = sj[0];
    *sd_x = sj[1];
    *wd_z = sj[2];
    *wd_x = sj[3];
    return 0;
}
