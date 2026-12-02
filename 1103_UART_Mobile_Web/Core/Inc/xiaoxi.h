/**
  ******************************************************************************
  * @file    xiaoxi.h
  * @brief   业务消息组帧与发送（ENV / ERR / ACK / TIME）
  * @note    帧格式：字段逗号分隔，行尾 '*XX' 为前面所有字符的异或（两位大写十六进制），
  *          再跟 CRLF。文本行便于串口助手直接看，也便于上位机按行重同步。
  ******************************************************************************
  */
#ifndef __XIAOXI_H
#define __XIAOXI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void XX_FaHang(const char *neirong);                      /* 补校验与换行后发出 */

void XX_FaENV(uint32_t xuhao, const char *shijian,
              uint8_t wd_z, uint8_t wd_x, uint8_t sd_z, uint8_t sd_x,
              uint8_t zhuangtai, uint8_t cuowu_ma);       /* 环境帧，每 2 秒一帧 */

void XX_FaERR(uint8_t cuowu_ma, const char *miaoshu);     /* 错误帧，事件触发 */

void XX_FaACK(const char *mingling, const char *jieguo, uint32_t xuhao);  /* 命令回执 */

void XX_FaTIME(const char *shijian, uint32_t xuhao);      /* 校时后的开发板时间回报 */

#ifdef __cplusplus
}
#endif

#endif /* __XIAOXI_H */
