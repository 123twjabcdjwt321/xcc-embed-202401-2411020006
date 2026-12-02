/**
  ******************************************************************************
  * @file    shu_ma_guan.h
  * @brief   6 位共阴数码管（FSMC Bank3 + TIM7 动态扫描）
  * @note    硬件：段码接 FSMC 数据线低 8 位，位选接高 8 位（各经一片 573 锁存），
  *          片选走 PG10 = NE3，所以一个 16 位写就是"位选 + 段码"同时锁存。
  ******************************************************************************
  */
#ifndef __SHU_MA_GUAN_H
#define __SHU_MA_GUAN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void SMG_ChuShi(void);                                   /* 配 FSMC Bank3、启动 TIM7 扫描 */
void SMG_ZanTing(void);                                  /* 暂停扫描（读 DHT11 时用，保护微秒时序） */
void SMG_HuiFu(void);                                    /* 恢复扫描 */
void SMG_QuanMie(void);                                  /* 6 位全灭 */
void SMG_XianShiShu6(const uint8_t *shu6);               /* 直接给 6 个待显示数字（0~9，其它值灭） */
void SMG_XianShiShiJian(uint8_t shi, uint8_t fen, uint8_t miao);  /* 显示 HHMMSS */

#ifdef __cplusplus
}
#endif

#endif /* __SHU_MA_GUAN_H */
