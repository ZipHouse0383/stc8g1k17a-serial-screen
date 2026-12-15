#include "stc8g.h"
#include "filesystem.h"
#include "parameter.h"
#include "iic.h"
#include "ssd1306.h"
#include "key.h"
#include "menu.h"
#include "control.h"
#include "systick.h"
#include "uart.h"
#include "serial_screen.h"
#include "menu_config_generated.h"
#include "system_clock.h"

static void SystemClock_Init(void)
{
    P_SW2 |= 0x80;
    CLKDIV = SYSTEM_CLOCK_DIVIDER;
    P_SW2 &= ~0x80;
}

void main(void)
{
    SystemClock_Init();
    FS_Init();
    Parameters_Init();
    I2C_Init();
    SSD1306_Init();
    Key_Init();
    UART_Init();
    Menu_Init(GENERATED_MENU_ROOT);
    Screen_Init();
    SysTick_Timer0_Init();

    SSD1306_Clear();
    Menu_FullRender();

    EA = 1; // 启用全局中断

    while (1)
    {
        Key_Scan();
        Screen_Task();
        Menu_Render();
        Control_Handle();
        PCON |= 0x01;
    }
}
