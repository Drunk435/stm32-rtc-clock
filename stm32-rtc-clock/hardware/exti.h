#ifndef __EXTI_H__
#define __EXTI_H__

#include "stm32f4xx.h"

void rtc_exti_init(void);    /* 配置EXTI线17，用于RTC闹钟中断 */

#endif
