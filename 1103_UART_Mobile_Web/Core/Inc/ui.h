/**
  ******************************************************************************
  * @file    ui.h
  * @brief   界面绘制（标题、时间条、日期、温湿度、DHT11 状态）
  * @note    版面与照片一致：上半部白底，下半部蓝底
  ******************************************************************************
  */
#ifndef __UI_H
#define __UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void UI_HuaJingTai(void);                                                /* 画一次性静态界面 */
void UI_HuaRiQi(void);                                                   /* 画日期 + 星期 */
void UI_HuaShiJian(void);                                                /* 画大号时间 */
void UI_HuaHuanJing(uint8_t sd_z, uint8_t sd_x, uint8_t wd_z, uint8_t wd_x);  /* 画温湿度 */
void UI_HuaZhuangTai(uint8_t ok);                                        /* 画 DHT11 状态 */

#ifdef __cplusplus
}
#endif

#endif /* __UI_H */
