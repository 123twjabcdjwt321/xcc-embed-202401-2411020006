/**
  ******************************************************************************
  * @file    xiaoxi.c
  * @brief   业务消息组帧与发送
  * @note    上位机只能靠行尾校验判断一帧是否完整，所以每一帧都必须带 '*XX'。
  *          发送用阻塞方式（100ms 超时），一帧最多几十字节，不会拖慢主循环。
  ******************************************************************************
  */
#include "xiaoxi.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

static const char xx_liu_jin_zhi[16] = {
    '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F'
};

/* 异或校验：对 '*' 之前的全部字符求异或 */
static uint8_t XX_XiaoYan(const char *s, uint16_t changdu)
{
    uint8_t x = 0U;
    uint16_t i;

    for (i = 0U; i < changdu; i++)
    {
        x ^= (uint8_t)s[i];
    }
    return x;
}

/**
  * @brief  在内容后面补 '*XX' 和 CRLF，然后从 USART1 发出
  */
void XX_FaHang(const char *neirong)
{
    char     hc[128];
    uint16_t n;
    uint8_t  x;

    if (neirong == NULL)
    {
        return;
    }

    n = (uint16_t)strlen(neirong);
    if (n == 0U || n > 120U)
    {
        return;                                   /* 太长直接丢，避免越界 */
    }

    x = XX_XiaoYan(neirong, n);

    memcpy(hc, neirong, n);
    hc[n]      = '*';
    hc[n + 1U] = xx_liu_jin_zhi[(x >> 4) & 0x0FU];
    hc[n + 2U] = xx_liu_jin_zhi[x & 0x0FU];
    hc[n + 3U] = '\r';
    hc[n + 4U] = '\n';

    (void)HAL_UART_Transmit(&huart1, (uint8_t *)hc, (uint16_t)(n + 5U), 100U);
}

/**
  * @brief  环境帧
  * @param  shijian: 已格式化好的 "2026-12-01 14:33:00"
  * @param  zhuangtai: 1 = 本次读取正常，0 = 失败（温湿度仍是上一次有效值）
  * @param  cuowu_ma: 失败时的错误码，正常时传 0
  * @note   例：ENV,0042,2026-12-01 14:33:00,24.1,47.0,OK,00*5A
  */
void XX_FaENV(uint32_t xuhao, const char *shijian,
              uint8_t wd_z, uint8_t wd_x, uint8_t sd_z, uint8_t sd_x,
              uint8_t zhuangtai, uint8_t cuowu_ma)
{
    char hc[96];

    if (zhuangtai != 0U)
    {
        (void)snprintf(hc, sizeof(hc),
                       "ENV,%04lu,%s,%u.%u,%u.%u,OK,00",
                       (unsigned long)xuhao, shijian,
                       (unsigned int)wd_z, (unsigned int)wd_x,
                       (unsigned int)sd_z, (unsigned int)sd_x);
    }
    else
    {
        (void)snprintf(hc, sizeof(hc),
                       "ENV,%04lu,%s,%u.%u,%u.%u,ERR,%02u",
                       (unsigned long)xuhao, shijian,
                       (unsigned int)wd_z, (unsigned int)wd_x,
                       (unsigned int)sd_z, (unsigned int)sd_x,
                       (unsigned int)cuowu_ma);
    }

    XX_FaHang(hc);
}

/**
  * @brief  错误帧（事件触发，立即发）
  * @note   例：ERR,01,DHT11_NO_ACK*3D
  */
void XX_FaERR(uint8_t cuowu_ma, const char *miaoshu)
{
    char hc[72];

    (void)snprintf(hc, sizeof(hc), "ERR,%02u,%s",
                   (unsigned int)cuowu_ma,
                   (miaoshu != NULL) ? miaoshu : "UNKNOWN");

    XX_FaHang(hc);
}

/**
  * @brief  命令回执
  * @note   例：ACK,SETTIME,OK,17*4E
  */
void XX_FaACK(const char *mingling, const char *jieguo, uint32_t xuhao)
{
    char hc[72];

    (void)snprintf(hc, sizeof(hc), "ACK,%s,%s,%lu",
                   (mingling != NULL) ? mingling : "UNKNOWN",
                   (jieguo != NULL) ? jieguo : "FAIL",
                   (unsigned long)xuhao);

    XX_FaHang(hc);
}

/**
  * @brief  校时完成后回报开发板自己的时间
  * @note   例：TIME,2026-12-01 14:33:00,17*5B
  */
void XX_FaTIME(const char *shijian, uint32_t xuhao)
{
    char hc[72];

    (void)snprintf(hc, sizeof(hc), "TIME,%s,%lu",
                   (shijian != NULL) ? shijian : "----",
                   (unsigned long)xuhao);

    XX_FaHang(hc);
}
