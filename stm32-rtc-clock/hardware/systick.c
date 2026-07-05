#include "stm32f4xx.h"

unsigned int ntime;        /* delay_ms倒计数值，SysTick_Handler每1ms递减 */
unsigned int nus_fac = 0;  /* delay_us系数：21MHz下1μs=21个周期 */

/*
 * SysTick初始化
 * 时钟=HCLK/8=21MHz, LOAD=20999 → 1ms中断一次
 */
void systick_init(void)
{
	SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK_Div8);
	nus_fac = 21;
	SysTick->LOAD = 20999;
	SysTick->VAL  = 0;
	SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
}

/*
 * 毫秒延时（中断方式）
 * 依赖SysTick_Handler递减ntime，ISR内调用会死循环
 */
void delay_ms(unsigned int nms)
{
	ntime = nms;
	while(ntime != 0);
}

/*
 * 微秒延时（轮询方式）
 * 临时接管SysTick，用完后恢复1ms配置
 * 可在ISR中使用，但频繁调用会导致1ms计时累积偏差
 */
void delay_us(unsigned int nus)
{
	SysTick->LOAD  = nus_fac * nus;
	SysTick->VAL   = 0;
	SysTick->CTRL  |= (1<<0);

	while(!(SysTick->CTRL & (1<<16)));

	SysTick->CTRL  &= ~(1<<0);
	SysTick->VAL   = 0;

	/* 恢复1ms模式，否则后续delay_ms永久卡死 */
	SysTick->LOAD  = 20999;
	SysTick->VAL   = 0;
	SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_TICKINT_Msk;
}
