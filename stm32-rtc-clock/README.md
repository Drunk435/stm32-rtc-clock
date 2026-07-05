# 基于 STM32F407 的 RTC 电子时钟系统

## 项目简介

在 STM32F407ZG 开发板上实现的一个电子时钟系统，支持年月日时分秒星期实时走时、按键调节时间和闹钟设置。RTC 时间每秒通过 USART1 串口发送到上位机，闹钟触发后蜂鸣器鸣叫，按任意键停止。

## 功能

- **实时走时**：年月日时分秒星期，RTC 硬件计时，掉电有备份电池不丢时间
- **时间设置**：四个按键可调节年月日时分秒星期，设置过程中 RTC 继续走时，按确认键后新时间才生效
- **闹钟功能**：可设置闹钟的时、分、秒及重复模式（每天/指定星期），闹钟触发后蜂鸣器鸣叫，按任意键停止
- **串口输出**：每秒通过 USART1（38400 波特率）发送当前时间到串口调试助手
- **容错处理**：LSE 晶振缺失时自动回退到内部 LSI，保证程序正常运行

## 硬件平台

- MCU：STM32F407ZGT6（ARM Cortex-M4，168MHz）
- 开发环境：Keil MDK (uVision)
- 外设库：STM32F4xx 标准外设库（SPL）
- 调试/烧录：ST-Link 仿真器

## 按键说明

| 按键 | 引脚 | 功能 |
|------|------|------|
| MODE | PE3 | 切换模式 / 切换设置字段 |
| UP | PE4 | 数值 +1 / 闹钟开关 |
| DOWN | PE2 | 数值 -1 / 进入闹钟设置 |
| ENTER | PA0 (WK_UP) | 确认保存 / 停止闹钟 |

## 代码架构

```
├── user/
│   ├── main.c               # 主程序：初始化、主循环、状态机、按键处理
│   ├── stm32f4xx_it.c       # 中断服务函数（SysTick_Handler）
│   ├── stm32f4xx_conf.h     # 外设库头文件配置
│   └── system_stm32f4xx.c   # 系统时钟初始化（168MHz）
├── hardware/
│   ├── RTC.c                # RTC 初始化、闹钟设置/关闭、RTC_Alarm_IRQHandler
│   ├── key.c / key.h        # 按键 GPIO 初始化 + 扫描消抖
│   ├── uart.c               # USART1 初始化 + fputc 重定向（printf → 串口）
│   ├── beep.c               # 蜂鸣器 GPIO 初始化/开/关（PF8）
│   ├── exti.c / exti.h      # EXTI17 配置（RTC 闹钟 → 中断通道）
│   ├── nvic.c / nvic.h      # NVIC 中断优先级配置
│   └── systick.c            # SysTick 初始化 + delay_ms/delay_us
├── fwlib/                   # STM32F4xx 标准外设库（官方文件）
└── core/                    # CMSIS 核心文件 + 启动文件
```

## 关键技术点

- **状态机设计**：NORMAL / SET_TIME / SET_ALARM 三种模式，`time_field` 索引实现字段切换
- **编辑缓冲区**：设置时修改 RAM 中的 `edit_*` 变量，确认后通过 `RTC_SetTime()`/`RTC_SetDate()` 一次性写入硬件
- **中断链路**：RTC 闹钟匹配 → EXTI17 上升沿 → NVIC 仲裁 → `RTC_Alarm_IRQHandler` → 置标志位 → 主循环检测 → 开蜂鸣器
- **printf 重定向**：重写 `fputc`，逐字符通过 `USART_SendData` 发送，依赖 Keil "Use MicroLIB" 选项
- **按键轮询**：主循环每 50ms 调用 `key_scan()`，10ms 消抖 + 松手等待，无中断
- **LSE 容错**：优先使用外部 32.768kHz 晶振，超时无响应自动回退到内部 LSI

## 构建与烧录

1. 使用 Keil MDK 打开 `template_zsq.uvprojx`
2. 确保勾选 **Options for Target → Target → Use MicroLIB**
3. 点击 Build (F7) 编译
4. 通过 ST-Link 连接开发板，点击 Download (F8) 烧录

## 串口输出示例

```
2026-06-09  Mon  14:25:30  Alarm:OFF 07:00:00 Everyday
2026-06-09  Mon  14:25:31  Alarm:OFF 07:00:00 Everyday
2026-06-09  Mon  14:25:32  Alarm:OFF 07:00:00 Everyday
```

## 已知问题

- 多数国产 STM32F407 开发板未焊接 32.768kHz LSE 晶振，程序会自动切换 LSI，但 LSI 精度差（±1%），一天可能误差数十分钟
- 如需高精度计时，建议焊接 LSE 晶振或使用带温补晶振（TCXO）的 RTC 模块
