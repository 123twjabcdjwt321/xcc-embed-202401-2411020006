/**
  ******************************************************************************
  * @file    shijian_tongbu.h
  * @brief   串口校时：接收电脑发来的时间，复位后自动对齐
  * @note    命令格式（ASCII，行尾 CR 或 LF 均可）：
  *            SETTIME,20261201150405,17*4E   —— 带序号与异或校验（网关用这种）
  *            T20261201150405                —— 简写，无序号无校验（旧脚本用这种）
  ******************************************************************************
  */
#ifndef __SHIJIAN_TONGBU_H
#define __SHIJIAN_TONGBU_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void SJTB_ChuShi(void);                                  /* 清接收缓冲与标志 */
void SJTB_LunXun(void);                                  /* 主循环里调用，轮询串口 */
uint8_t SJTB_QuXinShiJian(uint16_t *nian, uint8_t *yue, uint8_t *ri,
                          uint8_t *shi, uint8_t *fen, uint8_t *miao,
                          uint32_t *xuhao);              /* 取新时间，1 = 取到 */

#ifdef __cplusplus
}
#endif

#endif /* __SHIJIAN_TONGBU_H */
