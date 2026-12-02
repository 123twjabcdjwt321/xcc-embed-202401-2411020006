/**
  ******************************************************************************
  * @file    shi_zhong.c
  * @brief   软件时钟：秒进位、日期进位、闰年判断、星期计算
  ******************************************************************************
  */
#include "shi_zhong.h"

/* 当前时间（初值在 main.c 里由 SZ_SheZhi 设置） */
volatile uint16_t sz_nian = 2026U;
volatile uint8_t  sz_yue  = 11U;
volatile uint8_t  sz_ri   = 28U;
volatile uint8_t  sz_shi  = 10U;
volatile uint8_t  sz_fen  = 10U;
volatile uint8_t  sz_miao = 0U;
volatile uint8_t  sz_zhou = 6U;

/* 星期英文名，顺序与 sz_zhou 一一对应 */
static const char *const zhou_ming[7] =
{
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"
};

/**
  * @brief  判断是否闰年（能被 4 整除且不能被 100 整除，或能被 400 整除）
  */
static uint8_t SZ_RunNian(uint16_t nian)
{
    if (((nian % 4U) == 0U) && ((nian % 100U) != 0U))
    {
        return 1U;
    }
    if ((nian % 400U) == 0U)
    {
        return 1U;
    }
    return 0U;
}

/**
  * @brief  取某年某月的天数
  */
uint8_t SZ_YueTian(uint16_t nian, uint8_t yue)
{
    static const uint8_t tian[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if ((yue < 1U) || (yue > 12U))
    {
        return 31U;
    }
    if ((yue == 2U) && (SZ_RunNian(nian) != 0U))
    {
        return 29U;
    }
    return tian[yue - 1U];
}

/**
  * @brief  由年月日推算星期
  * @note   以 2000-01-01（星期六）为基准累加天数，比查表法更不容易写错
  * @retval 0 = 周日 … 6 = 周六
  */
static uint8_t SZ_ZhouJiSuan(uint16_t nian, uint8_t yue, uint8_t ri)
{
    uint32_t tian = 0;         /* 距离 2000-01-01 的天数 */
    uint16_t i;
    uint8_t j;

    for (i = 2000U; i < nian; i++)
    {
        tian += (SZ_RunNian(i) != 0U) ? 366U : 365U;
    }
    for (j = 1U; j < yue; j++)
    {
        tian += SZ_YueTian(nian, j);
    }
    tian += (uint32_t)(ri - 1U);

    return (uint8_t)((tian + 6U) % 7U);    /* +6：2000-01-01 是星期六 */
}

/**
  * @brief  设定初始时间，并同步算出星期
  */
void SZ_SheZhi(uint16_t nian, uint8_t yue, uint8_t ri,
               uint8_t shi, uint8_t fen, uint8_t miao)
{
    sz_nian = nian;
    sz_yue  = yue;
    sz_ri   = ri;
    sz_shi  = shi;
    sz_fen  = fen;
    sz_miao = miao;

    if (sz_yue < 1U)  sz_yue = 1U;
    if (sz_yue > 12U) sz_yue = 12U;
    if (sz_ri < 1U)   sz_ri = 1U;
    if (sz_ri > SZ_YueTian(sz_nian, sz_yue)) sz_ri = SZ_YueTian(sz_nian, sz_yue);

    sz_zhou = SZ_ZhouJiSuan(sz_nian, sz_yue, sz_ri);
}

/**
  * @brief  取两位十进制数字（如 "07" → 7）
  */
static uint8_t SZ_QuLiangWei(const char *p)
{
    return (uint8_t)((p[0] - '0') * 10 + (p[1] - '0'));
}

/**
  * @brief  用编译时刻作为初始时间（每次重新编译自动更新，等于电脑当前时间）
  * @note   __DATE__ 形如 "Dec  1 2026"（日小于 10 时前面多一个空格）
  *         __TIME__ 形如 "14:23:05"
  *         所以只要在烧录前重新编译 main.c，屏上时间就是编译那一刻的电脑时间
  */
void SZ_SheZhiBianYiShiJian(void)
{
    static const char *const yue_ming[12] =
    {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    const char *riqi = __DATE__;             /* 编译日期 */
    const char *shike = __TIME__;            /* 编译时刻 */
    uint16_t nian;
    uint8_t yue = 1U, ri, i;

    /* 年：取最后 4 位 */
    nian = (uint16_t)((riqi[7] - '0') * 1000 + (riqi[8] - '0') * 100 +
                      (riqi[9] - '0') * 10 + (riqi[10] - '0'));

    /* 月：前 3 个字母比对英文缩写 */
    for (i = 0U; i < 12U; i++)
    {
        if ((riqi[0] == yue_ming[i][0]) && (riqi[1] == yue_ming[i][1]) && (riqi[2] == yue_ming[i][2]))
        {
            yue = (uint8_t)(i + 1U);
            break;
        }
    }

    /* 日：位置 4、5，可能为 " 1" 这种形式 */
    if (riqi[4] == ' ')
    {
        ri = (uint8_t)(riqi[5] - '0');
    }
    else
    {
        ri = SZ_QuLiangWei(&riqi[4]);
    }

    SZ_SheZhi(nian, yue, ri,
              SZ_QuLiangWei(&shike[0]),      /* 时 */
              SZ_QuLiangWei(&shike[3]),      /* 分 */
              SZ_QuLiangWei(&shike[6]));     /* 秒 */
}

/**
  * @brief  时间前进 1 秒，处理秒/分/时/日/月/年的进位
  */void SZ_Zou(void)
{
    sz_miao++;
    if (sz_miao >= 60U)
    {
        sz_miao = 0U;
        sz_fen++;
        if (sz_fen >= 60U)
        {
            sz_fen = 0U;
            sz_shi++;
            if (sz_shi >= 24U)
            {
                sz_shi = 0U;
                sz_ri++;
                if (sz_ri > SZ_YueTian(sz_nian, sz_yue))
                {
                    sz_ri = 1U;
                    sz_yue++;
                    if (sz_yue > 12U)
                    {
                        sz_yue = 1U;
                        sz_nian++;
                    }
                }
                sz_zhou = SZ_ZhouJiSuan(sz_nian, sz_yue, sz_ri);
            }
        }
    }
}

/**
  * @brief  取星期的英文名称（对应照片上的 Saturday 等字样）
  */
const char *SZ_ZhouMing(uint8_t zhou)
{
    if (zhou > 6U)
    {
        zhou = 0U;
    }
    return zhou_ming[zhou];
}
