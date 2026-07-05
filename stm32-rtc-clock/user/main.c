/*
 * 基于STM32F407ZG RTC的电子时钟系统
 *
 * 功能：
 *   1. 年月日时分秒星期实时走时，每秒通过USART1串口输出
 *   2. 四个按键可调节时间和闹钟时间
 *   3. 设置过程中RTC继续走动，按确认键后新时间才生效
 *   4. 闹钟触发后蜂鸣器鸣叫，按任意键停止
 *
 * 按键分配：
 *   PE3(MODE键)  → 切换模式 / 切换设置字段
 *   PE4(UP键)    → 数值+1 / 闹钟开关
 *   PE2(DOWN键)  → 数值-1 / 进入闹钟设置
 *   PA0(ENTER键) → 确认保存 / 停止闹钟
 */

#include "stm32f4xx.h"
#include "stdio.h"

/* 外部函数声明 */
void key_init(void);
uint8_t key_scan(void);
void beep_init(void);
void beep_on(void);
void beep_off(void);
void usart1_init(int bound);
void rtc_init(void);
void rtc_alarm_init(void);
void rtc_alarm_set(uint8_t hour, uint8_t minute, uint8_t second, uint8_t weekday);
void rtc_alarm_off(void);
void rtc_exti_init(void);
void rtc_nvic_init(void);
void systick_init(void);
void delay_ms(unsigned int nms);
void delay_us(unsigned int nus);

extern uint8_t rtc_alarm_flag;   /* 闹钟触发标志，RTC_Alarm_IRQHandler 置1，main 循环检测 */

/* 按键值 */
#define KEY_NONE  0
#define KEY_MODE  1
#define KEY_UP    2
#define KEY_DOWN  3
#define KEY_ENTER 4

/* 工作模式 */
#define MODE_NORMAL    0
#define MODE_SET_TIME  1
#define MODE_SET_ALARM 2

/* 时间设置字段 */
#define FLD_YEAR    0
#define FLD_MONTH   1
#define FLD_DATE    2
#define FLD_HOUR    3
#define FLD_MINUTE  4
#define FLD_SECOND  5
#define FLD_WEEKDAY 6
#define FLD_TIME_MAX 7

/* 闹钟设置字段 */
#define AFLD_HOUR    0
#define AFLD_MINUTE  1
#define AFLD_SECOND  2
#define AFLD_WEEKDAY 3
#define AFLD_ALARM_MAX 4

/* 星期对照表 (1=Mon ~ 7=Sun) */
const char *week_str[] = {"", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

/* 获取某年某月的天数 (2000-2099范围内，能被4整除就是闰年) */
uint8_t get_month_days(uint8_t year, uint8_t month)
{
	if(month == 2)
		return (year % 4) == 0 ? 29 : 28;
	else if(month == 4 || month == 6 || month == 9 || month == 11)
		return 30;
	else
		return 31;
}


int main(void)
{
	/* ---- 初始化 ---- */
	systick_init();       /* 必须最先，delay依赖SysTick */
	key_init();
	beep_init();
	usart1_init(38400);
	delay_ms(200);
	rtc_init();
	rtc_exti_init();
	rtc_nvic_init();
	rtc_alarm_init();
	/* 以上四个RTC初始化顺序不能调换：RTC→EXTI→NVIC→Alarm使能 */

	printf("\r\n========== STM32 RTC Electronic Clock ==========\r\n");
	printf("MODE=set time  DOWN=set alarm  UP=alarm on/off  ENTER=confirm\r\n");
	printf("Alarm repeat: 0=Everyday  1=Mon  2=Tue  3=Wed  4=Thu  5=Fri  6=Sat  7=Sun\r\n");
	printf("================================================\r\n\r\n");

	/* 闹钟默认值 */
	uint8_t alarm_hour   = 7;
	uint8_t alarm_minute = 0;
	uint8_t alarm_second = 0;
	uint8_t alarm_weekday = 0;   /* 0=每天 */
	uint8_t alarm_onoff  = 0;    /* 默认关闭 */

	/*
	 * 编辑缓冲区：进入设置模式时从RTC拷贝过来，修改的是这里的值。
	 * 按ENTER或MODE走完后才写入RTC硬件，实现"设置中时间继续走"。
	 */
	uint8_t edit_year    = 0;
	uint8_t edit_month   = 0;
	uint8_t edit_date    = 0;
	uint8_t edit_hour    = 0;
	uint8_t edit_minute  = 0;
	uint8_t edit_second  = 0;
	uint8_t edit_weekday = 0;

	uint8_t mode        = MODE_NORMAL;
	uint8_t time_field  = FLD_YEAR;
	uint8_t alarm_field = AFLD_HOUR;
	uint8_t last_sec    = 0xFF;    /* 初始化为255确保首次循环立即输出 */
	uint8_t key_val;

	/* 主循环 */
	while(1)
	{
		/* 读RTC时间（必须先GetTime再GetDate，读Time时硬件锁存Date） */
		RTC_TimeTypeDef t;
		RTC_DateTypeDef d;
		RTC_GetTime(RTC_Format_BIN, &t);
		RTC_GetDate(RTC_Format_BIN, &d);

		/* 每2秒串口输出一次（偶数秒触发） */
		if(t.RTC_Seconds != last_sec && (t.RTC_Seconds % 2) == 0)
		{
			last_sec = t.RTC_Seconds;

			if(mode == MODE_NORMAL)
			{
				printf("20%02d-%02d-%02d  %s  %02d:%02d:%02d  Alarm:%s %02d:%02d:%02d %s\r\n",
					d.RTC_Year, d.RTC_Month, d.RTC_Date,
					week_str[d.RTC_WeekDay],
					t.RTC_Hours, t.RTC_Minutes, t.RTC_Seconds,
					alarm_onoff ? "ON " : "OFF",
					alarm_hour, alarm_minute, alarm_second,
					alarm_weekday ? week_str[alarm_weekday] : "Everyday");
			}
			else
			{
				printf("[Running] 20%02d-%02d-%02d  %s  %02d:%02d:%02d\r\n",
					d.RTC_Year, d.RTC_Month, d.RTC_Date,
					week_str[d.RTC_WeekDay],
					t.RTC_Hours, t.RTC_Minutes, t.RTC_Seconds);
			}
		}

		/* 闹钟响了就开蜂鸣器，一直响到用户按键为止 */
		if(rtc_alarm_flag == 1)
		{
			beep_on();
			printf("\r\n!!! ALARM !!!  Press any key to stop !!!\r\n");
		}

		/* 按键处理 */
		key_val = key_scan();
		if(key_val != KEY_NONE)
		{
			/*
			 * 闹钟响时，任意按键的第一作用是关闹钟。
			 * 必须同时 beep_off + rtc_alarm_off + 清标志位，
			 * 缺一不可：如果只清标志位不关硬件闹钟，
			 * 旧版（屏蔽秒时）下一秒又会匹配触发。
			 */
			if(rtc_alarm_flag == 1)
			{
				beep_off();
				rtc_alarm_off();
				rtc_alarm_flag = 0;
				alarm_onoff  = 0;
				printf("[Alarm Stopped]\r\n");

				if(mode != MODE_NORMAL)
				{
					mode = MODE_NORMAL;
					last_sec = 0xFF;
					printf("--- Back to Normal ---\r\n\r\n");
				}
				continue;   /* 关闹钟的按键不触发其他功能 */
			}

			/* ========== 正常模式 ========== */
			if(mode == MODE_NORMAL)
			{
				if(key_val == KEY_MODE)
				{
					/* 进入时间设置，先快照当前RTC时间 */
					mode       = MODE_SET_TIME;
					time_field = FLD_YEAR;
					edit_year    = d.RTC_Year;
					edit_month   = d.RTC_Month;
					edit_date    = d.RTC_Date;
					edit_hour    = t.RTC_Hours;
					edit_minute  = t.RTC_Minutes;
					edit_second  = t.RTC_Seconds;
					edit_weekday = d.RTC_WeekDay;

					printf("\r\n--- Set Time Mode ---\r\n");
					printf("  MODE=next field  UP=+1  DOWN=-1  ENTER=save\r\n");
					printf("  Now editing: [Year] = 20%02d\r\n\r\n", edit_year);
				}
				else if(key_val == KEY_UP)
				{
					alarm_onoff = !alarm_onoff;
					if(alarm_onoff)
					{
						rtc_alarm_set(alarm_hour, alarm_minute, alarm_second, alarm_weekday);
						printf("[Alarm ON]  %02d:%02d:%02d %s\r\n", alarm_hour, alarm_minute, alarm_second,
							alarm_weekday ? week_str[alarm_weekday] : "Everyday");
					}
					else
					{
						rtc_alarm_off();
						printf("[Alarm OFF]\r\n");
					}
				}
				else if(key_val == KEY_DOWN)
				{
					mode        = MODE_SET_ALARM;
					alarm_field = AFLD_HOUR;
					printf("\r\n--- Set Alarm Mode ---\r\n");
					printf("  MODE=next  UP=+1  DOWN=-1  ENTER=save\r\n");
					printf("  Now editing: [Hour] = %02d\r\n\r\n", alarm_hour);
				}
			}

			/* ========== 时间设置模式 ========== */
			else if(mode == MODE_SET_TIME)
			{
				if(key_val == KEY_MODE)
				{
					time_field++;

					if(time_field >= FLD_TIME_MAX)
					{
						/* 走完7个字段，自动保存 */
						RTC_TimeTypeDef st;
						RTC_DateTypeDef sd;
						st.RTC_Hours   = edit_hour;
						st.RTC_Minutes = edit_minute;
						st.RTC_Seconds = edit_second;
						RTC_SetTime(RTC_Format_BIN, &st);
						sd.RTC_Year    = edit_year;
						sd.RTC_Month   = edit_month;
						sd.RTC_Date    = edit_date;
						sd.RTC_WeekDay = edit_weekday;
						RTC_SetDate(RTC_Format_BIN, &sd);

						mode = MODE_NORMAL;
						last_sec = 0xFF;
						printf("--- Time Saved (MODE complete) ---\r\n\r\n");
					}
					else
					{
						const char *fname[] = {"Year","Month","Date","Hour","Minute","Second","Weekday"};
						uint8_t fval[] = {edit_year,edit_month,edit_date,edit_hour,edit_minute,edit_second,edit_weekday};
						printf("  Now editing: [%s] = %02d\r\n", fname[time_field], fval[time_field]);
						if(time_field == FLD_YEAR)
							printf("  (value: 20%02d)\r\n", edit_year);
						printf("\r\n");
					}
				}
				else if(key_val == KEY_UP)
				{
					switch(time_field)
					{
						case FLD_YEAR:    edit_year++;
						                  if(edit_year > 99) edit_year = 0;
						                  if(edit_date > get_month_days(edit_year, edit_month))
						                      edit_date = get_month_days(edit_year, edit_month);
						                  break;
						case FLD_MONTH:   edit_month++;
						                  if(edit_month > 12) edit_month = 1;
						                  if(edit_date > get_month_days(edit_year, edit_month))
						                      edit_date = get_month_days(edit_year, edit_month);
						                  break;
						case FLD_DATE:    edit_date++;
						                  if(edit_date > get_month_days(edit_year, edit_month))
						                      edit_date = 1;
						                  break;
						case FLD_HOUR:    edit_hour++;    if(edit_hour    > 23) edit_hour    = 0;  break;
						case FLD_MINUTE:  edit_minute++;  if(edit_minute  > 59) edit_minute  = 0;  break;
						case FLD_SECOND:  edit_second++;  if(edit_second  > 59) edit_second  = 0;  break;
						case FLD_WEEKDAY: edit_weekday++; if(edit_weekday > 7)  edit_weekday = 1;  break;
					}

					const char *fname[] = {"Year","Month","Date","Hour","Minute","Second","Weekday"};
					uint8_t fval[] = {edit_year,edit_month,edit_date,edit_hour,edit_minute,edit_second,edit_weekday};
					printf("  [%s] = %02d", fname[time_field], fval[time_field]);
					if(time_field == FLD_YEAR) printf(" (20%02d)", edit_year);
					printf("\r\n");
				}
				else if(key_val == KEY_DOWN)
				{
					switch(time_field)
					{
						case FLD_YEAR:    if(edit_year    == 0)  edit_year    = 99; else edit_year--;
						                  if(edit_date > get_month_days(edit_year, edit_month))
						                      edit_date = get_month_days(edit_year, edit_month);
						                  break;
						case FLD_MONTH:   if(edit_month   == 1)  edit_month   = 12; else edit_month--;
						                  if(edit_date > get_month_days(edit_year, edit_month))
						                      edit_date = get_month_days(edit_year, edit_month);
						                  break;
						case FLD_DATE:    if(edit_date    == 1)  edit_date    = get_month_days(edit_year, edit_month);
						                  else edit_date--;
						                  break;
						case FLD_HOUR:    if(edit_hour    == 0)  edit_hour    = 23; else edit_hour--;    break;
						case FLD_MINUTE:  if(edit_minute  == 0)  edit_minute  = 59; else edit_minute--;  break;
						case FLD_SECOND:  if(edit_second  == 0)  edit_second  = 59; else edit_second--;  break;
						case FLD_WEEKDAY: if(edit_weekday == 1)  edit_weekday = 7;  else edit_weekday--; break;
					}

					const char *fname[] = {"Year","Month","Date","Hour","Minute","Second","Weekday"};
					uint8_t fval[] = {edit_year,edit_month,edit_date,edit_hour,edit_minute,edit_second,edit_weekday};
					printf("  [%s] = %02d", fname[time_field], fval[time_field]);
					if(time_field == FLD_YEAR) printf(" (20%02d)", edit_year);
					printf("\r\n");
				}
				else if(key_val == KEY_ENTER)
				{
					RTC_TimeTypeDef st;
					RTC_DateTypeDef sd;
					st.RTC_Hours   = edit_hour;
					st.RTC_Minutes = edit_minute;
					st.RTC_Seconds = edit_second;
					RTC_SetTime(RTC_Format_BIN, &st);
					sd.RTC_Year    = edit_year;
					sd.RTC_Month   = edit_month;
					sd.RTC_Date    = edit_date;
					sd.RTC_WeekDay = edit_weekday;
					RTC_SetDate(RTC_Format_BIN, &sd);

					mode = MODE_NORMAL;
					last_sec = 0xFF;
					printf("--- Time Saved (ENTER) ---\r\n\r\n");
				}
			}

			/* ========== 闹钟设置模式 ========== */
			else if(mode == MODE_SET_ALARM)
			{
				if(key_val == KEY_MODE)
				{
					alarm_field++;
					if(alarm_field >= AFLD_ALARM_MAX)
					{
						alarm_onoff = 1;
						rtc_alarm_set(alarm_hour, alarm_minute, alarm_second, alarm_weekday);
						mode = MODE_NORMAL;
						printf("--- Alarm Saved: %02d:%02d:%02d %s ---\r\n\r\n",
							alarm_hour, alarm_minute, alarm_second,
							alarm_weekday ? week_str[alarm_weekday] : "Everyday");
					}
					else if(alarm_field == AFLD_MINUTE)
						printf("  Now editing: [Minute] = %02d\r\n\r\n", alarm_minute);
					else if(alarm_field == AFLD_SECOND)
						printf("  Now editing: [Second] = %02d\r\n\r\n", alarm_second);
					else if(alarm_field == AFLD_WEEKDAY)
					{
						printf("  Now editing: [Repeat] = %s\r\n",
							alarm_weekday ? week_str[alarm_weekday] : "Everyday");
						printf("  (0=Everyday  1=Mon  2=Tue  3=Wed  4=Thu  5=Fri  6=Sat  7=Sun)\r\n\r\n");
					}
				}
				else if(key_val == KEY_UP)
				{
					if(alarm_field == AFLD_HOUR)
					{
						alarm_hour++;
						if(alarm_hour > 23) alarm_hour = 0;
						printf("  [Hour] = %02d\r\n", alarm_hour);
					}
					else if(alarm_field == AFLD_MINUTE)
					{
						alarm_minute++;
						if(alarm_minute > 59) alarm_minute = 0;
						printf("  [Minute] = %02d\r\n", alarm_minute);
					}
					else if(alarm_field == AFLD_SECOND)
					{
						alarm_second++;
						if(alarm_second > 59) alarm_second = 0;
						printf("  [Second] = %02d\r\n", alarm_second);
					}
					else
					{
						alarm_weekday++;
						if(alarm_weekday > 7) alarm_weekday = 0;
						printf("  [Repeat] = %s\r\n",
							alarm_weekday ? week_str[alarm_weekday] : "Everyday");
					}
				}
				else if(key_val == KEY_DOWN)
				{
					if(alarm_field == AFLD_HOUR)
					{
						if(alarm_hour == 0) alarm_hour = 23; else alarm_hour--;
						printf("  [Hour] = %02d\r\n", alarm_hour);
					}
					else if(alarm_field == AFLD_MINUTE)
					{
						if(alarm_minute == 0) alarm_minute = 59; else alarm_minute--;
						printf("  [Minute] = %02d\r\n", alarm_minute);
					}
					else if(alarm_field == AFLD_SECOND)
					{
						if(alarm_second == 0) alarm_second = 59; else alarm_second--;
						printf("  [Second] = %02d\r\n", alarm_second);
					}
					else
					{
						if(alarm_weekday == 0) alarm_weekday = 7; else alarm_weekday--;
						printf("  [Repeat] = %s\r\n",
							alarm_weekday ? week_str[alarm_weekday] : "Everyday");
					}
				}
				else if(key_val == KEY_ENTER)
				{
					alarm_onoff = 1;
					rtc_alarm_set(alarm_hour, alarm_minute, alarm_second, alarm_weekday);
					mode = MODE_NORMAL;
					printf("--- Alarm Saved: %02d:%02d:%02d %s ---\r\n\r\n",
						alarm_hour, alarm_minute, alarm_second,
						alarm_weekday ? week_str[alarm_weekday] : "Everyday");
				}
			}
		}

		delay_ms(50);   /* 50ms一轮，按键响应够快，CPU不空转 */
	}
}
