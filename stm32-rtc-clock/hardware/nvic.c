#include "stm32f4xx.h"

/*
 * 配置RTC闹钟的中断优先级
 * 分组2：2位抢占(0-3) + 2位响应(0-3)
 * 抢占优先级=1：中等级别，比SysTick高，确保闹钟不会被delay阻塞
 */
void rtc_nvic_init(void)
{
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

	NVIC_InitTypeDef nvic;
	nvic.NVIC_IRQChannel                   = RTC_Alarm_IRQn;
	nvic.NVIC_IRQChannelCmd                = ENABLE;
	nvic.NVIC_IRQChannelPreemptionPriority = 1;
	nvic.NVIC_IRQChannelSubPriority        = 0;

	NVIC_Init(&nvic);
}
