#include "stm32f4xx.h"
#include "key.h"

extern void delay_ms(unsigned int nms);

/*
 * 按键硬件：
 *   PE3(MODE)、PE4(UP)、PE2(DOWN): 一端接GPIO，一端接GND → 上拉输入，按下为低
 *   PA0(ENTER): 一端接GPIO，一端接VCC → 下拉输入，按下为高
 */
void key_init(void)
{
	GPIO_InitTypeDef a;

	/* PE2、PE3、PE4 上拉输入 */
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);
	a.GPIO_Mode = GPIO_Mode_IN;
	a.GPIO_Pin  = GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4;
	a.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(GPIOE, &a);

	/* PA0 下拉输入 */
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
	a.GPIO_Mode = GPIO_Mode_IN;
	a.GPIO_Pin  = GPIO_Pin_0;
	a.GPIO_PuPd = GPIO_PuPd_DOWN;
	GPIO_Init(GPIOA, &a);
}

/*
 * 按键扫描：轮询四个按键，消抖10ms，等待松开后返回键值
 */
uint8_t key_scan(void)
{
	/* PE3 — MODE键，低电平有效 */
	if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_3) == 0)
	{
		delay_ms(10);
		if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_3) == 0)
		{
			while(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_3) == 0);  /* 等松开 */
			return KEY_MODE;
		}
	}

	/* PE4 — UP键，低电平有效 */
	if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4) == 0)
	{
		delay_ms(10);
		if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4) == 0)
		{
			while(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_4) == 0);
			return KEY_UP;
		}
	}

	/* PE2 — DOWN键，低电平有效 */
	if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_2) == 0)
	{
		delay_ms(10);
		if(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_2) == 0)
		{
			while(GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_2) == 0);
			return KEY_DOWN;
		}
	}

	/* PA0 — ENTER键，高电平有效 */
	if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0) == 1)
	{
		delay_ms(10);
		if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0) == 1)
		{
			while(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0) == 1);
			return KEY_ENTER;
		}
	}

	return KEY_NONE;
}
