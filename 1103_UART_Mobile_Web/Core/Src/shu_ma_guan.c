/**
  ******************************************************************************
  * @file    shu_ma_guan.c
  * @brief   6 位共阴数码管驱动：FSMC Bank3 一次写入，TIM7 每 1ms 换一位
  * @note    为什么这样接：
  *          段码 d0~d7 和位选 d8~d13 各自挂在两片 74HC573 上，写 NE3 区地址时
  *          FSMC 的 NWE 上升沿同时锁存两片，于是"一次 16 位写"就完成一位的刷新。
  *          6 位轮流点亮，6ms 一轮，约 166Hz，人眼看不到闪。
  ******************************************************************************
  */
#include "shu_ma_guan.h"

#define SMG_DI_ZHI     ((volatile uint16_t *)0x68000000UL)   /* FSMC Bank3 基址 = NE3 */

/* 共阴段码：0~9，最后一项 0xFF 表示全灭（用于超范围数字、空白位） */
static const uint8_t smg_duan[11] = {
    0xC0U, 0xF9U, 0xA4U, 0xB0U, 0x99U, 0x92U,
    0x82U, 0xF8U, 0x80U, 0x90U, 0xFFU
};

static uint8_t smg_huan[6] = {10U, 10U, 10U, 10U, 10U, 10U};  /* 6 位待显示数字，初值全灭 */
static uint8_t smg_wei = 0U;                                   /* 当前扫到第几位 */
static uint8_t smg_ting = 0U;                                  /* 1 = 暂停扫描 */

/**
  * @brief  初始化：配 PG10 复用、Bank3 时序，启动 TIM7 1ms 中断
  */
void SMG_ChuShi(void)
{
    GPIO_InitTypeDef jg = {0};

    /* 1. FSMC 时钟（液晶那边已开，这里再保险开一次）与 GPIOG 时钟 */
    RCC->AHB3ENR |= RCC_AHB3ENR_FSMCEN;
    __HAL_RCC_GPIOG_CLK_ENABLE();

    /* 2. PG10 = NE3 = 数码管片选，复用推挽 */
    jg.Mode      = GPIO_MODE_AF_PP;
    jg.Pull      = GPIO_NOPULL;
    jg.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    jg.Alternate = GPIO_AF12_FSMC;
    jg.Pin       = GPIO_PIN_10;
    HAL_GPIO_Init(GPIOG, &jg);

    /* 3. Bank3 控制寄存器 BTCR[4]：使能、SRAM 类型、16 位总线、写使能 */
    FSMC_Bank1->BTCR[4] = FSMC_BCR1_MBKEN | FSMC_BCR1_MWID_0 | FSMC_BCR1_WREN;

    /* 4. Bank3 时序 BTCR[5]：地址建立 15、地址保持 15、数据建立 60 个 HCLK
          （对齐 CubeMX 给 Bank3 生成的参数，锁存器余量足够，1ms 才写两次，慢一点无所谓） */
    FSMC_Bank1->BTCR[5] = (uint32_t)15U | ((uint32_t)15U << 4) | ((uint32_t)60U << 8);

    /* 5. 先把 6 位全部灭掉，避免上电瞬间 6 位同时亮成一排 A */
    SMG_QuanMie();

    /* 6. TIM7：APB1 定时器时钟 84MHz，÷84 = 1MHz，再 ÷1000 = 1ms 中断 */
    RCC->APB1ENR |= RCC_APB1ENR_TIM7EN;

    TIM7->CR1  = 0U;
    TIM7->PSC  = 84U - 1U;
    TIM7->ARR  = 1000U - 1U;
    TIM7->CNT  = 0U;
    TIM7->EGR  = TIM_EGR_UG;          /* 立即把 PSC 装进计数器 */
    TIM7->SR   = 0U;
    TIM7->DIER |= TIM_DIER_UIE;

    HAL_NVIC_SetPriority(TIM7_IRQn, 2U, 0U);   /* 比 TIM6 稍高，扫描节奏更稳 */
    HAL_NVIC_EnableIRQ(TIM7_IRQn);

    TIM7->CR1 |= TIM_CR1_CEN;
}

/**
  * @brief  暂停/恢复扫描（读 DHT11 时用）
  * @note   扫描中断本身只有几十纳秒，但 DHT11 的高电平脉宽只有 26~28us 或 70us，
  *         中途被拉长会把 0 读成 1，所以读之前干脆停掉。
  */
void SMG_ZanTing(void)
{
    smg_ting = 1U;
    SMG_QuanMie();
}

void SMG_HuiFu(void)
{
    smg_ting = 0U;
}

/**
  * @brief  6 位全灭
  */
void SMG_QuanMie(void)
{
    *SMG_DI_ZHI = 0xFFFFU;            /* 位选全关（低有效）+ 段码全灭 */
}

/**
  * @brief  把 6 个数字交给扫描器显示，函数本身不阻塞
  * @param  shu6: 6 个元素的数组，元素 0 在最左位
  */
void SMG_XianShiShu6(const uint8_t *shu6)
{
    uint8_t i;

    for (i = 0U; i < 6U; i++)
    {
        smg_huan[i] = (shu6[i] <= 9U) ? shu6[i] : 10U;   /* 非法值当空白处理 */
    }
}

/**
  * @brief  显示时分秒：HHMMSS
  */
void SMG_XianShiShiJian(uint8_t shi, uint8_t fen, uint8_t miao)
{
    uint8_t shu6[6];

    shu6[0] = (uint8_t)(shi  / 10U);
    shu6[1] = (uint8_t)(shi  % 10U);
    shu6[2] = (uint8_t)(fen  / 10U);
    shu6[3] = (uint8_t)(fen  % 10U);
    shu6[4] = (uint8_t)(miao / 10U);
    shu6[5] = (uint8_t)(miao % 10U);

    SMG_XianShiShu6(shu6);
}

/**
  * @brief  TIM7 中断：每 1ms 换一位
  */
void TIM7_IRQHandler(void)
{
    uint16_t wei_xuan;
    uint8_t  shu;

    if ((TIM7->SR & TIM_SR_UIF) == 0U)
    {
        return;
    }
    TIM7->SR = ~TIM_SR_UIF;                       /* 清中断标志 */

    if (smg_ting != 0U)
    {
        return;                                   /* 暂停期间只清标志，不刷新 */
    }

    /* 位选：低有效，第 n 位把 d8+n 拉低 */
    wei_xuan = (uint16_t)((0xFFU ^ (uint8_t)(1U << smg_wei)) << 8);
    shu      = smg_huan[smg_wei];

    *SMG_DI_ZHI = (uint16_t)(wei_xuan | 0xFFU);        /* 先送到新位并灭段，消影 */
    *SMG_DI_ZHI = (uint16_t)(wei_xuan | smg_duan[shu]);/* 再点亮这一位的段码 */

    smg_wei++;
    if (smg_wei >= 6U)
    {
        smg_wei = 0U;
    }
}
