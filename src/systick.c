#include "stc8g.h"
#include "key.h"
#include "menu.h"
#include "system_clock.h"

#define SYSTICK_RELOAD  (65536UL - (SYSTEM_CLOCK_HZ / 1000UL))

static volatile unsigned int systick_ms = 0;

void SysTick_Timer0_Init(void) // 1毫秒@6.000MHz
{
    AUXR |= 0x80;                              // 定时器时钟1T模式
    TMOD &= 0xF0;                              // 设置定时器模式
    TL0 = (unsigned char)SYSTICK_RELOAD;       // 设置定时初始值
    TH0 = (unsigned char)(SYSTICK_RELOAD >> 8);
    TF0 = 0;                                   // 清除TF0标志
    TR0 = 1;                                   // 定时器0开始计时
    ET0 = 1;                                   // 使能定时器0中断
}

unsigned int SysTick_GetMs(void)
{
    unsigned int tick;
    bit ea_backup;

    ea_backup = EA;
    EA = 0;
    tick = systick_ms;
    EA = ea_backup;

    return tick;
}

void Systick_Handler(void) interrupt 1
{
    TF0 = 0; // 清除中断标志位
    systick_ms++;
    Key_Tick();
    Menu_Tick();
}
