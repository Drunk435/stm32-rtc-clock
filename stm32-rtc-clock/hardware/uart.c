#include "stm32f4xx.h"
#include "stdio.h"

/*
 * USART1初始化
 * TX=PA9, RX=PA10, 使用复用功能AF7(USART1)
 * 8数据位,1停止位,无校验,无流控
 */
void usart1_init(int bound)
{
	/* 使能时钟 */
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);

	/* PA9→TX, PA10→RX 复用为USART1 */
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource9,  GPIO_AF_USART1);
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);

	/* GPIO配置：复用推挽、上拉 */
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9 | GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_UP;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	/* USART通信参数 */
	USART_InitTypeDef USART_InitStructure;
	USART_InitStructure.USART_BaudRate            = bound;
	USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits            = USART_StopBits_1;
	USART_InitStructure.USART_Parity              = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART1, &USART_InitStructure);

	USART_Cmd(USART1, ENABLE);
}

/*
 * 重写fputc，把printf重定向到USART1
 * 前提：Keil必须勾选"Use MicroLIB"，否则这个fputc不会被printf调用
 * 用TXE而非TC：TXE在复位后就置位，TC在首次发送前状态不确定可能导致卡死
 */
int fputc(int ch, FILE *f)
{
	while (!(USART1->SR & USART_FLAG_TXE));
	USART_SendData(USART1, (unsigned char)ch);
	return (ch);
}
