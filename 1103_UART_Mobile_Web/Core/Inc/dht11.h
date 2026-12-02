/**
  ******************************************************************************
  * @file    dht11.h
  * @brief   DHT11 温湿度传感器驱动头文件
  * @note    数据线 DQ 接 PC13（原理图中 U11 的 DQ → PC13，外部 4.7K 上拉到 3.3V）
  ******************************************************************************
  */
#ifndef __DHT11_H
#define __DHT11_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 数据线端口与引脚，换线时只改这两行 */
#define DHT11_DK    GPIOC
#define DHT11_J     GPIO_PIN_13

uint8_t DHT11_Init(void);        /* 初始化（含 DWT 延时、上电稳定） */
uint8_t DHT11_DuQu(uint8_t *sd_z, uint8_t *sd_x,
                   uint8_t *wd_z, uint8_t *wd_x);   /* 读一次温湿度 */

#ifdef __cplusplus
}
#endif

#endif /* __DHT11_H */
