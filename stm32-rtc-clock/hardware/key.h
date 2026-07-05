#ifndef __KEY_H__           /* 防止头文件被重复包含 */
#define __KEY_H__

#include "stm32f4xx.h"        /* 包含STM32F4寄存器定义，GPIO操作需要 */

/* 按键返回值定义 — 用宏定义给每个按键一个有意义的名字 */
#define KEY_NONE  0           /* 无按键按下，返回0 */
#define KEY_MODE  1           /* MODE键：切换模式 / 切换设置字段 */
#define KEY_UP    2           /* UP键：  数值+1 */
#define KEY_DOWN  3           /* DOWN键：数值-1 */
#define KEY_ENTER 4           /* ENTER键：确认保存 / 停止闹钟 */

void key_init(void);          /* 按键GPIO初始化函数声明 */
uint8_t key_scan(void);       /* 按键扫描函数声明，返回按键值 */

#endif
