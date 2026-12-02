/**
  ******************************************************************************
  * @file    shijian_tongbu.c
  * @brief   串口校时：解析电脑下发的 SETTIME 命令，交给 main 应用并回执
  * @note    支持两种写法（CR 或 LF 结尾均可）：
  *            SETTIME,20261201150405,17*4E      —— 带序号与校验（网关用这种）
  *            T20261201150405                    —— 简写，无序号无校验（脚本用这种）
  *          用轮询方式读 DR，不开接收中断，避免打断 DHT11 的微秒级时序。
  ******************************************************************************
  */
#include "shijian_tongbu.h"
#include "usart.h"
#include <string.h>

#define SJTB_HANG_MAX   72U      /* 一行最多收多少字节 */

static char    rx_hang[SJTB_HANG_MAX];
static uint8_t rx_chang = 0U;

static uint16_t xin_nian  = 2026U;
static uint8_t  xin_yue   = 1U;
static uint8_t  xin_ri    = 1U;
static uint8_t  xin_shi   = 0U;
static uint8_t  xin_fen   = 0U;
static uint8_t  xin_miao  = 0U;
static uint32_t xin_xuhao = 0U;
static uint8_t  xin_biao  = 0U;

/**
  * @brief  清状态（上电时调用一次）
  */
void SJTB_ChuShi(void)
{
    rx_chang  = 0U;
    rx_hang[0] = '\0';
    xin_biao  = 0U;
    xin_xuhao = 0U;
}

/**
  * @brief  校验 '*XX' 这两位是不是前面字符的异或
  * @retval 1 = 通过
  */
static uint8_t SJTB_ChaXiaoYan(const char *s, uint16_t changdu, const char *wei)
{
    uint8_t  x = 0U;
    uint8_t  hi;
    uint8_t  lo;
    uint16_t i;

    for (i = 0U; i < changdu; i++)
    {
        x ^= (uint8_t)s[i];
    }

    hi = (uint8_t)wei[0];
    lo = (uint8_t)wei[1];

    if ((hi >= '0') && (hi <= '9'))      { hi = (uint8_t)(hi - '0'); }
    else if ((hi >= 'A') && (hi <= 'F')) { hi = (uint8_t)(hi - 'A' + 10U); }
    else if ((hi >= 'a') && (hi <= 'f')) { hi = (uint8_t)(hi - 'a' + 10U); }
    else { return 0U; }

    if ((lo >= '0') && (lo <= '9'))      { lo = (uint8_t)(lo - '0'); }
    else if ((lo >= 'A') && (lo <= 'F')) { lo = (uint8_t)(lo - 'A' + 10U); }
    else if ((lo >= 'a') && (lo <= 'f')) { lo = (uint8_t)(lo - 'a' + 10U); }
    else { return 0U; }

    return (((uint8_t)((hi << 4) | lo) == x) ? 1U : 0U);
}

/**
  * @brief  解析一行：SETTIME,14位数字[,序号][*XX] 或 T14位数字
  */
static void SJTB_JieXi(void)
{
    char    *p = rx_hang;
    char    *xing;
    uint8_t  shu[14];
    uint8_t  geshu = 0U;
    uint32_t xuhao = 0U;
    uint16_t nian;
    uint8_t  yue, ri, shi, fen, miao;

    /* 1. 有 '*' 先验校验再截断，防止半帧被当成合法时间 */
    xing = strchr(rx_hang, '*');
    if (xing != NULL)
    {
        if ((uint16_t)(xing - rx_hang) > (SJTB_HANG_MAX - 3U))
        {
            return;
        }
        if (SJTB_ChaXiaoYan(rx_hang, (uint16_t)(xing - rx_hang), xing + 1) == 0U)
        {
            return;                       /* 校验错，整帧丢弃 */
        }
        *xing = '\0';
    }
    else if (strchr(rx_hang, ',') != NULL)
    {
        return;                           /* 带逗号却不带校验，来源不可信 */
    }

    /* 2. 识别命令头 */
    if (strncmp(p, "SETTIME", 7U) == 0)
    {
        p += 7;
    }
    else if ((p[0] == 'T') || (p[0] == 't'))
    {
        p += 1;
    }
    else
    {
        return;                           /* 其它命令一律忽略 */
    }

    /* 3. 收集前 14 位数字 */
    while ((*p != '\0') && (geshu < 14U))
    {
        if ((*p >= '0') && (*p <= '9'))
        {
            shu[geshu] = (uint8_t)(*p - '0');
            geshu++;
        }
        p++;
    }
    if (geshu < 14U)
    {
        return;
    }

    /* 4. 继续往后找序号（没有则为 0） */
    while ((*p != '\0') && ((*p < '0') || (*p > '9')))
    {
        p++;
    }
    while ((*p >= '0') && (*p <= '9'))
    {
        xuhao = (xuhao * 10U) + (uint32_t)(*p - '0');
        p++;
    }

    nian = (uint16_t)(shu[0] * 1000 + shu[1] * 100 + shu[2] * 10 + shu[3]);
    yue  = (uint8_t)(shu[4] * 10 + shu[5]);
    ri   = (uint8_t)(shu[6] * 10 + shu[7]);
    shi  = (uint8_t)(shu[8] * 10 + shu[9]);
    fen  = (uint8_t)(shu[10] * 10 + shu[11]);
    miao = (uint8_t)(shu[12] * 10 + shu[13]);

    /* 5. 合法性检查（月份天数由 shi_zhong.c 的 SZ_SheZhi 再核一次） */
    if ((nian < 2000U) || (nian > 2099U)) { return; }
    if ((yue < 1U) || (yue > 12U))        { return; }
    if ((ri < 1U) || (ri > 31U))          { return; }
    if (shi > 23U)                        { return; }
    if (fen > 59U)                        { return; }
    if (miao > 59U)                       { return; }

    xin_nian  = nian;
    xin_yue   = yue;
    xin_ri    = ri;
    xin_shi   = shi;
    xin_fen   = fen;
    xin_miao  = miao;
    xin_xuhao = xuhao;
    xin_biao  = 1U;
}

/**
  * @brief  轮询串口：有字节就读，遇到回车换行就解析一行
  */
void SJTB_LunXun(void)
{
    uint8_t c;

    while (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_RXNE) != RESET)
    {
        c = (uint8_t)(huart1.Instance->DR & 0xFFU);

        if ((c == '\r') || (c == '\n'))
        {
            if (rx_chang > 0U)
            {
                rx_hang[rx_chang] = '\0';
                SJTB_JieXi();
                rx_chang = 0U;
            }
        }
        else if (rx_chang < (SJTB_HANG_MAX - 1U))
        {
            rx_hang[rx_chang] = (char)c;
            rx_chang++;
            rx_hang[rx_chang] = '\0';
        }
        else
        {
            rx_chang = 0U;                /* 超长，丢弃重收 */
        }
    }
}

/**
  * @brief  取一次新时间
  * @retval 1 = 取到了（同时清标志），0 = 没有
  */
uint8_t SJTB_QuXinShiJian(uint16_t *nian, uint8_t *yue, uint8_t *ri,
                          uint8_t *shi, uint8_t *fen, uint8_t *miao,
                          uint32_t *xuhao)
{
    if (xin_biao == 0U)
    {
        return 0U;
    }

    *nian = xin_nian;
    *yue  = xin_yue;
    *ri   = xin_ri;
    *shi  = xin_shi;
    *fen  = xin_fen;
    *miao = xin_miao;
    if (xuhao != NULL)
    {
        *xuhao = xin_xuhao;
    }

    xin_biao = 0U;
    return 1U;
}
