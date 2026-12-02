/**
  ******************************************************************************
  * @file    ui.c
  * @brief   界面绘制：按目标效果图排版（横屏 320×240）
  ******************************************************************************
  */
#include "ui.h"
#include "lcd.h"
#include "shi_zhong.h"
#include <stdio.h>

/* 版面参数（单位：像素） */
#define BT_Y    12U     /* 标题纵坐标 */
#define SJT_X   64U     /* 绿色时间条左边界 */
#define SJT_Y   42U     /* 绿色时间条上边界 */
#define SJT_K   192U    /* 时间条宽度 */
#define SJT_G   44U     /* 时间条高度 */
#define RQ_Y    96U     /* 日期纵坐标 */
#define LQ_Y    150U    /* 下半部蓝色区域起始纵坐标 */
#define WD_Y    166U    /* 温度行纵坐标 */
#define SD_Y    192U    /* 湿度行纵坐标 */
#define ZT_Y    216U    /* 状态行纵坐标 */
#define ZM_X    12U     /* 左边距 */

/**
  * @brief  画静态界面（只在开机时调用一次）
  */
void UI_HuaJingTai(void)
{
    /* 1. 上半部白底 + 下半部蓝底 + 分界灰线 */
    LCD_QingPing(BAI);
    LCD_TianChong(0U, LQ_Y, LCD_KUAN - 1U, LCD_GAO - 1U, LAN);
    LCD_TianChong(0U, LQ_Y - 1U, LCD_KUAN - 1U, LQ_Y - 1U, HUI);

    /* 2. 标题：灰色、居中 */
    LCD_XianShiChuan((uint16_t)((LCD_KUAN - LCD_ChuanKuan("USART Clock + DHT11 Monitor", 1U)) / 2U),
                     BT_Y, "USART Clock + DHT11 Monitor", HUI, HUI, 1U);

    /* 3. 绿色时间条底色（时间数字由 UI_HuaShiJian 填进去） */
    LCD_TianChong(SJT_X, SJT_Y, SJT_X + SJT_K - 1U, SJT_Y + SJT_G - 1U, LV);
}

/**
  * @brief  画大号时间：红字、放大 2 倍、居中压在绿色条上
  */
void UI_HuaShiJian(void)
{
    char hc[12];        /* 格式化缓冲，形如 "10:10:00" */

    snprintf(hc, sizeof(hc), "%02u:%02u:%02u",
             (unsigned int)sz_shi, (unsigned int)sz_fen, (unsigned int)sz_miao);

    /* 先把整条时间条重刷成绿色，避免上一位数字留下残影 */
    LCD_TianChong(SJT_X, SJT_Y, SJT_X + SJT_K - 1U, SJT_Y + SJT_G - 1U, LV);

    LCD_XianShiChuan((uint16_t)(SJT_X + (SJT_K - LCD_ChuanKuan(hc, 2U)) / 2U),
                     SJT_Y + 6U, hc, HONG, LV, 2U);
}

/**
  * @brief  画日期与星期：蓝字、居中、白底
  */
void UI_HuaRiQi(void)
{
    char hc[32];

    snprintf(hc, sizeof(hc), "%04u-%02u-%02u %s",
             (unsigned int)sz_nian, (unsigned int)sz_yue, (unsigned int)sz_ri,
             SZ_ZhouMing(sz_zhou));

    /* 日期行宽 18 个字符，先擦掉整行再写，跨天时不会出现叠加 */
    LCD_TianChong(0U, RQ_Y, LCD_KUAN - 1U, RQ_Y + 15U, BAI);
    LCD_XianShiChuan((uint16_t)((LCD_KUAN - LCD_ChuanKuan(hc, 1U)) / 2U),
                     RQ_Y, hc, LAN, BAI, 1U);
}

/**
  * @brief  画温度、湿度两行：青字、蓝底
  * @param  sd_z：湿度整数  sd_x：湿度小数  wd_z：温度整数  wd_x：温度小数
  */
void UI_HuaHuanJing(uint8_t sd_z, uint8_t sd_x, uint8_t wd_z, uint8_t wd_x)
{
    char hc[24];

    /* 两行一起清，减少闪烁 */
    LCD_TianChong(0U, WD_Y, 219U, SD_Y + 15U, LAN);

    snprintf(hc, sizeof(hc), "Temp: %u.%u C", (unsigned int)wd_z, (unsigned int)wd_x);
    LCD_XianShiChuan(ZM_X, WD_Y, hc, QING, LAN, 1U);

    snprintf(hc, sizeof(hc), "Humi: %u.%u %%RH", (unsigned int)sd_z, (unsigned int)sd_x);
    LCD_XianShiChuan(ZM_X, SD_Y, hc, QING, LAN, 1U);
}

/**
  * @brief  画 DHT11 状态：OK 或 FAIL，白字、蓝底
  */
void UI_HuaZhuangTai(uint8_t ok)
{
    LCD_TianChong(0U, ZT_Y, 139U, ZT_Y + 15U, LAN);

    if (ok != 0U)
    {
        LCD_XianShiChuan(ZM_X, ZT_Y, "DHT11: OK", BAI, LAN, 1U);
    }
    else
    {
        LCD_XianShiChuan(ZM_X, ZT_Y, "DHT11: FAIL", BAI, LAN, 1U);
    }
}
