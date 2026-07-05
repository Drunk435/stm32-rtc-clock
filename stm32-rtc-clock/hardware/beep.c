#include "stm32f4xx.h"

/* 蜂鸣器：PF8，推挽输出，低电平不响，高电平响 */

void beep_init(void)
{
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOF, ENABLE);
	GPIO_InitTypeDef a0;
	a0.GPIO_Mode = GPIO_Mode_OUT;
	a0.GPIO_Pin = GPIO_Pin_8;
	GPIO_Init(GPIOF, &a0);
	GPIO_ResetBits(GPIOF, GPIO_Pin_8);   /* 初始不响 */
}

void beep_on(void)
{
	GPIO_SetBits(GPIOF, GPIO_Pin_8);
}

void beep_off(void)
{
	GPIO_ResetBits(GPIOF, GPIO_Pin_8);
}
