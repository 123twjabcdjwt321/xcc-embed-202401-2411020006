/**
  ******************************************************************************
  * @file    shi_zhong.h
  * @brief   软件时钟（软 RTC）头文件
  * @note    由 TIM6 每 1 秒中断置标志，主循环调用 SZ_Zou() 让时间前进 1 秒
  ******************************************************************************
  */
#ifndef __SHI_ZHONG_H
#define __SHI_ZHONG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 全局时间变量 */
extern volatile uint16_t sz_nian;   /* 年 */
extern volatile uint8_t  sz_yue;    /* 月 */
extern volatile uint8_t  sz_ri;     /* 日 */
extern volatile uint8_t  sz_shi;    /* 时 */
extern volatile uint8_t  sz_fen;    /* 分 */
extern volatile uint8_t  sz_miao;   /* 秒 */
extern volatile uint8_t  sz_zhou;   /* 星期，0 = 周日，6 = 周六 */

void SZ_SheZhi(uint16_t nian, uint8_t yue, uint8_t ri,
               uint8_t shi, uint8_t fen, uint8_t miao);   /* 设定初始时间 */
void SZ_SheZhiBianYiShiJian(void);                /* 用编译时刻(__DATE__/__TIME__)作为初始时间 */
void SZ_Zou(void);                                            /* 时间前进 1 秒 */
uint8_t SZ_YueTian(uint16_t nian, uint8_t yue);               /* 取某年某月的天数 */
const char *SZ_ZhouMing(uint8_t zhou);                        /* 取星期的英文名 */

#ifdef __cplusplus
}
#endif

#endif /* __SHI_ZHONG_H */
