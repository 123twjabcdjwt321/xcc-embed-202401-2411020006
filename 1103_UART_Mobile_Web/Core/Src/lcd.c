/**
  ******************************************************************************
  * @file    lcd.c
  * @brief   ILI9341 液晶屏驱动（FSMC 接口）
  * @note    1. 片选 CS  → PG12（FSMC_NE4，Bank4 基地址 0x6C000000）
  *          2. 数据/命令 RS → PF12（FSMC_A6）
  *          3. 写 WR → PD5（FSMC_NWE），读 RD → PD4（FSMC_NOE）
  *          4. 数据线 DB0~DB15 → PD14/PD15/PD0/PD1/PE7~PE15/PD8/PD9/PD10
  ******************************************************************************
  */
#include "lcd.h"

/* --------------------------------------------------------------------------
 * 一、FSMC 地址映射
 * 16 位总线时，CPU 字节地址的 bit[n+1] 对应 FSMC 的 A[n]，
 * 因此 A6（接 RS）对应的字节地址偏移是 0x80：
 *   RS = 0 → 写命令；RS = 1 → 写数据
 * -------------------------------------------------------------------------- */
#define LCD_ML_ADDR   (*(volatile uint16_t *)0x6C000000UL)   /* 命令寄存器（A6 = 0） */
#define LCD_SJ_ADDR   (*(volatile uint16_t *)0x6C000080UL)   /* 数据寄存器（A6 = 1） */

/* 扫描方向：0x28 为横屏（320×240）。
   如果上电后图像上下颠倒或左右镜像，按下面顺序改：
   0x68 → 左右镜像；0xA8 → 上下颠倒；0xE8 → 旋转 180° */
#define LCD_MADCTL    0x28U

/* --------------------------------------------------------------------------
 * 二、底层读写
 * -------------------------------------------------------------------------- */
static void LCD_XieMingLing(uint16_t ml)
{
    LCD_ML_ADDR = ml;      /* 写命令 */
}

static void LCD_XieShuJu(uint16_t sj)
{
    LCD_SJ_ADDR = sj;      /* 写数据 */
}

/* 设置显示窗口（后续写入的数据会自动填满这个矩形区域） */
static void LCD_SheChuang(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    LCD_XieMingLing(0x2A);                 /* 列地址设置 */
    LCD_XieShuJu(x1 >> 8);
    LCD_XieShuJu(x1 & 0xFFU);
    LCD_XieShuJu(x2 >> 8);
    LCD_XieShuJu(x2 & 0xFFU);

    LCD_XieMingLing(0x2B);                 /* 行地址设置 */
    LCD_XieShuJu(y1 >> 8);
    LCD_XieShuJu(y1 & 0xFFU);
    LCD_XieShuJu(y2 >> 8);
    LCD_XieShuJu(y2 & 0xFFU);

    LCD_XieMingLing(0x2C);                 /* 开始写显存 */
}

/* --------------------------------------------------------------------------
 * 三、FSMC 引脚与 Bank4 时序配置（全部在代码里完成，不依赖 CubeMX）
 * -------------------------------------------------------------------------- */
static void LCD_FSMC_Init(void)
{
    GPIO_InitTypeDef jg = {0};

    /* 1. 打开 FSMC 与用到的 GPIO 时钟 */
    RCC->AHB3ENR |= RCC_AHB3ENR_FSMCEN;
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    /* 2. 全部复用为 FSMC 功能（AF12），推挽输出、最高速 */
    jg.Mode      = GPIO_MODE_AF_PP;
    jg.Pull      = GPIO_NOPULL;
    jg.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    jg.Alternate = GPIO_AF12_FSMC;

    /* PD0/PD1 = D2/D3，PD4 = NOE，PD5 = NWE，PD8~PD10 = D13~D15，PD14/PD15 = D0/D1 */
    jg.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
             GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &jg);

    /* PE7~PE15 = D4~D12 */
    jg.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 |
             GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &jg);

    /* PF12 = A6 = 液晶 RS */
    jg.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOF, &jg);

    /* PG12 = NE4 = 液晶 CS */
    jg.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOG, &jg);

    /* 3. Bank4 控制寄存器：使能、SRAM 类型、16 位总线、允许写 */
    FSMC_Bank1->BTCR[6] = FSMC_BCR1_MBKEN | FSMC_BCR1_MWID_0 | FSMC_BCR1_WREN;

    /* 4. Bank4 时序寄存器：地址建立 6 个 HCLK，数据建立 30 个 HCLK
          （HCLK = 168MHz 时约 180ns，对 ILI9341 足够宽裕） */
    FSMC_Bank1->BTCR[7] = (uint32_t)6U | ((uint32_t)30U << 8);
}

/* --------------------------------------------------------------------------
 * 四、ILI9341 面板寄存器初始化
 * -------------------------------------------------------------------------- */
static void LCD_MianBanInit(void)
{
    HAL_Delay(50);

    LCD_XieMingLing(0xCF);
    LCD_XieShuJu(0x00); LCD_XieShuJu(0xC1); LCD_XieShuJu(0x30);

    LCD_XieMingLing(0xED);
    LCD_XieShuJu(0x64); LCD_XieShuJu(0x03); LCD_XieShuJu(0x12); LCD_XieShuJu(0x81);

    LCD_XieMingLing(0xE8);
    LCD_XieShuJu(0x85); LCD_XieShuJu(0x10); LCD_XieShuJu(0x7A);

    LCD_XieMingLing(0xCB);
    LCD_XieShuJu(0x39); LCD_XieShuJu(0x2C); LCD_XieShuJu(0x00);
    LCD_XieShuJu(0x34); LCD_XieShuJu(0x02);

    LCD_XieMingLing(0xF7);
    LCD_XieShuJu(0x20);

    LCD_XieMingLing(0xEA);
    LCD_XieShuJu(0x00); LCD_XieShuJu(0x00);

    LCD_XieMingLing(0xC0);                 /* 电源控制 */
    LCD_XieShuJu(0x1B);

    HAL_Delay(150);
    LCD_XieMingLing(0x11);                 /* 退出睡眠 */
    HAL_Delay(120);

    LCD_XieMingLing(0x3A);                 /* 像素格式：16 位 RGB565 */
    LCD_XieShuJu(0x55);

    LCD_XieMingLing(0x36);                 /* 扫描方向 */
    LCD_XieShuJu(LCD_MADCTL);

    LCD_XieMingLing(0x29);                 /* 开显示 */
    HAL_Delay(20);
}

/* --------------------------------------------------------------------------
 * 五、对外接口
 * -------------------------------------------------------------------------- */
void LCD_Init(void)
{
    LCD_FSMC_Init();
    LCD_MianBanInit();
}

void LCD_TianChong(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t yanse)
{
    uint32_t zs;                           /* 总像素个数 */
    uint32_t i;

    LCD_SheChuang(x1, y1, x2, y2);
    zs = (uint32_t)(x2 - x1 + 1U) * (uint32_t)(y2 - y1 + 1U);
    for (i = 0; i < zs; i++)
    {
        LCD_XieShuJu(yanse);
    }
}

void LCD_QingPing(uint16_t yanse)
{
    LCD_TianChong(0U, 0U, LCD_KUAN - 1U, LCD_GAO - 1U, yanse);
}

void LCD_HuaDian(uint16_t x, uint16_t y, uint16_t yanse)
{
    if ((x >= LCD_KUAN) || (y >= LCD_GAO))
    {
        return;
    }
    LCD_SheChuang(x, y, x, y);
    LCD_XieShuJu(yanse);
}

/**
  * @brief  显示一个 8×16 字符
  * @param  x,y：左上角坐标
  * @param  zi ：ASCII 字符（0x20~0x7E）
  * @param  qs ：前景色（字色）
  * @param  bs ：背景色（与前景色相同则不擦背景，速度快）
  * @param  fd ：放大倍数（1 = 8×16，2 = 16×32，3 = 24×48）
  */
void LCD_XianShiZi(uint16_t x, uint16_t y, unsigned char zi,
                   uint16_t qs, uint16_t bs, uint8_t fd)
{
    const unsigned char *moban;            /* 字模 */
    uint8_t hang, lie, dian;               /* 行、列、点 */
    uint16_t kd, gd;

    if ((zi < 0x20U) || (zi > 0x7EU))
    {
        zi = '?';
    }
    moban = aci_8x16[zi - 0x20];

    kd = (uint16_t)(8U * fd);
    gd = (uint16_t)(16U * fd);

    /* 需要背景色时先整块擦干净，避免旧字残留 */
    if (bs != qs)
    {
        LCD_TianChong(x, y, x + kd - 1U, y + gd - 1U, bs);
    }

    for (hang = 0; hang < 16U; hang++)
    {
        dian = moban[hang];                /* 一行 8 个点，低位在左 */
        for (lie = 0; lie < 8U; lie++)
        {
            if ((dian & (1U << lie)) != 0U)
            {
                LCD_TianChong(x + (uint16_t)(lie * fd),
                              y + (uint16_t)(hang * fd),
                              x + (uint16_t)(lie * fd) + fd - 1U,
                              y + (uint16_t)(hang * fd) + fd - 1U,
                              qs);
            }
        }
    }
}

/**
  * @brief  显示字符串（逐个字符调用 LCD_XianShiZi）
  */
void LCD_XianShiChuan(uint16_t x, uint16_t y, const char *chuan,
                      uint16_t qs, uint16_t bs, uint8_t fd)
{
    uint16_t jianju = (uint16_t)(8U * fd + fd);   /* 字符宽度 + 字间距 */

    while (*chuan != '\0')
    {
        LCD_XianShiZi(x, y, (unsigned char)(*chuan), qs, bs, fd);
        x += jianju;
        chuan++;
    }
}

/**
  * @brief  取字符串显示后的像素宽度（用于居中排版）
  */
uint16_t LCD_ChuanKuan(const char *chuan, uint8_t fd)
{
    uint16_t geshu = 0;

    while (*chuan != '\0')
    {
        geshu++;
        chuan++;
    }
    if (geshu == 0U)
    {
        return 0U;
    }
    return (uint16_t)(geshu * (8U * fd + fd) - fd);
}
