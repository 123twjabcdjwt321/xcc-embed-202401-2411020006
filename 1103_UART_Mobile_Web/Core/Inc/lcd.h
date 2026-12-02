/**
  ******************************************************************************
  * @file    lcd.h
  * @brief   ILI9341 液晶屏驱动（FSMC 接口）头文件
  * @note    屏幕接在 FSMC Bank4（NE4），RS 接 FSMC_A6，16 位数据总线
  ******************************************************************************
  */
#ifndef __LCD_H
#define __LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 屏幕分辨率：ILI9341 横屏 320 × 240 */
#define LCD_KUAN   320U
#define LCD_GAO    240U

/* RGB565 颜色（用拼音首字母命名，方便记忆） */
#define BAI     0xFFFFU   /* 白 */
#define HEI     0x0000U   /* 黑 */
#define HONG    0xF800U   /* 红 */
#define LV      0x07E0U   /* 绿 */
#define LAN     0x001FU   /* 蓝 */
#define QING    0x07FFU   /* 青 */
#define HUI     0x8410U   /* 灰 */

/* 8×16 ASCII 点阵字库（数组在 lcd_zi_ku.c 中定义） */
extern const unsigned char aci_8x16[95][16];

/* 函数声明：拼音命名，含义见注释 */
void LCD_Init(void);                                                          /* 液晶初始化 */
void LCD_QingPing(uint16_t yanse);                                            /* 整屏清成单色 */
void LCD_TianChong(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t yanse);  /* 矩形填充 */
void LCD_HuaDian(uint16_t x, uint16_t y, uint16_t yanse);                     /* 画一个像素点 */
void LCD_XianShiZi(uint16_t x, uint16_t y, unsigned char zi,
                   uint16_t qs, uint16_t bs, uint8_t fd);                     /* 显示一个字符 */
void LCD_XianShiChuan(uint16_t x, uint16_t y, const char *chuan,
                      uint16_t qs, uint16_t bs, uint8_t fd);                  /* 显示一串字符 */
uint16_t LCD_ChuanKuan(const char *chuan, uint8_t fd);                        /* 取字符串像素宽度 */

#ifdef __cplusplus
}
#endif

#endif /* __LCD_H */
