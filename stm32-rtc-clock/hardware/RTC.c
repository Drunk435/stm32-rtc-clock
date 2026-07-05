#include "stm32f4xx.h"

/*
 * 闹钟标志位：ISR中置1，main循环检测并处理蜂鸣器
 * 不用在ISR里直接操作蜂鸣器，保持ISR简洁
 */
uint8_t rtc_alarm_flag = 0;

/*
 * RTC初始化
 * 时钟源优先LSE(32.768kHz)，超时无响应则回退LSI(~32kHz)
 * 分频：LSE: 32768/(128×256)=1Hz  LSI: ≈32000/(125×256)≈1Hz
 * 首次上电用备份寄存器判断，写入默认时间并标记
 */
void rtc_init(void)
{
	RTC_InitTypeDef RTC_InitStruct;
	RTC_TimeTypeDef RTC_TimeStruct;
	RTC_DateTypeDef RTC_DateStruct;

	/* RTC寄存器在备份域，需要先解写保护 */
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR, ENABLE);
	PWR_BackupAccessCmd(ENABLE);

	/* 尝试LSE，超时则用LSI */
	RCC_LSEConfig(RCC_LSE_ON);
	uint32_t timeout = 0;
	while(RCC_GetFlagStatus(RCC_FLAG_LSERDY) != SET)
	{
		timeout++;
		if(timeout > 0x3FFFFF)
		{
			RCC_LSEConfig(RCC_LSE_OFF);
			RCC_RTCCLKConfig(RCC_RTCCLKSource_LSI);
			break;
		}
	}
	if(timeout <= 0x3FFFFF)
		RCC_RTCCLKConfig(RCC_RTCCLKSource_LSE);
	RCC_RTCCLKCmd(ENABLE);

	/* 根据时钟源选分频系数 */
	if(timeout <= 0x3FFFFF)
		RTC_InitStruct.RTC_AsynchPrediv = 0x7F;   /* LSE: 32768/128/256=1Hz */
	else
		RTC_InitStruct.RTC_AsynchPrediv = 0x7C;   /* LSI: ~32000/125/256≈1Hz */
	RTC_InitStruct.RTC_HourFormat   = RTC_HourFormat_24;
	RTC_InitStruct.RTC_SynchPrediv  = 0xFF;
	RTC_Init(&RTC_InitStruct);

	/* 首次上电写默认时间，用备份寄存器做标记（有电池时掉电不丢） */
	if(RTC_ReadBackupRegister(RTC_BKP_DR0) != 0x66)
	{
		RTC_TimeStruct.RTC_Hours   = 23;
		RTC_TimeStruct.RTC_Minutes = 59;
		RTC_TimeStruct.RTC_Seconds = 55;
		RTC_SetTime(RTC_Format_BIN, &RTC_TimeStruct);

		RTC_DateStruct.RTC_Year    = 26;
		RTC_DateStruct.RTC_Month   = 5;
		RTC_DateStruct.RTC_Date    = 22;
		RTC_DateStruct.RTC_WeekDay = 4;
		RTC_SetDate(RTC_Format_BIN, &RTC_DateStruct);

		RTC_WriteBackupRegister(RTC_BKP_DR0, 0x66);
	}
}

/*
 * 闹钟A初始化：默认时间7:00，屏蔽秒和日期/星期，每次触发走EXTI17→NVIC→ISR
 */
void rtc_alarm_init(void)
{
	RTC_AlarmTypeDef alarm;

	RTC_AlarmStructInit(&alarm);
	alarm.RTC_AlarmTime.RTC_Hours   = 7;
	alarm.RTC_AlarmTime.RTC_Minutes = 0;
	alarm.RTC_AlarmTime.RTC_Seconds = 0;
	alarm.RTC_AlarmMask = RTC_AlarmMask_DateWeekDay | RTC_AlarmMask_Seconds;
	alarm.RTC_AlarmDateWeekDaySel = RTC_AlarmDateWeekDaySel_Date;

	RTC_SetAlarm(RTC_Format_BIN, RTC_Alarm_A, &alarm);
	RTC_ITConfig(RTC_IT_ALRA, ENABLE);
}

/*
 * 设置闹钟并立即使能
 * 闹钟寄存器使能时写保护，需要先关→写→开
 */
void rtc_alarm_set(uint8_t hour, uint8_t minute, uint8_t second, uint8_t weekday)
{
	RTC_AlarmTypeDef alarm;

	RTC_AlarmStructInit(&alarm);
	alarm.RTC_AlarmTime.RTC_Hours   = hour;
	alarm.RTC_AlarmTime.RTC_Minutes = minute;
	alarm.RTC_AlarmTime.RTC_Seconds = second;
	alarm.RTC_AlarmMask = RTC_AlarmMask_None;    /* 精确到秒 */

	if(weekday == 0)
	{
		alarm.RTC_AlarmMask |= RTC_AlarmMask_DateWeekDay;
		alarm.RTC_AlarmDateWeekDaySel = RTC_AlarmDateWeekDaySel_Date;
	}
	else
	{
		alarm.RTC_AlarmDateWeekDaySel = RTC_AlarmDateWeekDaySel_WeekDay;
		alarm.RTC_AlarmDateWeekDay = weekday;
	}

	RTC_AlarmCmd(RTC_Alarm_A, DISABLE);
	RTC_SetAlarm(RTC_Format_BIN, RTC_Alarm_A, &alarm);
	RTC_AlarmCmd(RTC_Alarm_A, ENABLE);
}

/* 关闭闹钟A */
void rtc_alarm_off(void)
{
	RTC_AlarmCmd(RTC_Alarm_A, DISABLE);
}

/*
 * RTC闹钟A中断服务函数
 * 路径：RTC匹配→EXTI17上升沿→NVIC→此处
 * 函数名必须和启动文件向量表一致
 */
void RTC_Alarm_IRQHandler(void)
{
	if(RTC_GetITStatus(RTC_IT_ALRA) != RESET)
	{
		/* 清除RTC和EXTI两处标志位，漏一个都会反复进中断 */
		RTC_ClearITPendingBit(RTC_IT_ALRA);
		EXTI_ClearITPendingBit(EXTI_Line17);
		rtc_alarm_flag = 1;    /* 通知主循环 */
	}
}
