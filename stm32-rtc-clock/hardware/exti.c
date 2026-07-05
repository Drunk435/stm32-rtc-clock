#include "stm32f4xx.h"

/*
 * 配置EXTI线17，连接RTC闹钟到中断系统
 * EXTI17在硬件上固定连RTC闹钟，不需要SYSCFG_EXTILineConfig映射
 * 上升沿触发：闹钟匹配时信号从低→高，检测沿比检测电平更安全（不会反复触发）
 */
void rtc_exti_init(void)
{
	EXTI_InitTypeDef exti;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

	exti.EXTI_Line    = EXTI_Line17;
	exti.EXTI_Mode    = EXTI_Mode_Interrupt;
	exti.EXTI_Trigger = EXTI_Trigger_Rising;
	exti.EXTI_LineCmd = ENABLE;

	EXTI_Init(&exti);
}
