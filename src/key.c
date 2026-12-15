#include "stc8g.h"

volatile bit key_scan_flag = 0;        // 按键扫描标志位

static bit key_down      = 0;          // 按下状态
static bit key_long_down = 0;          // 长按状态

bit key_num    = 0;                    // 按键编号
bit key_click  = 0;                    // 按键点击标志位
bit key_long   = 0;                    // 长按标志位
bit key_repeat = 0;                    // 长按步进标志位

void Key_Init(void)
{
    P5M0 &= ~((1 << 4) | (1 << 5));    // 配置按键引脚为准双向口
    P5M1 &= ~((1 << 4) | (1 << 5));
    P54 = P55 = 1;                     // 写入1以开启上拉
}

void Key_Tick(void)
{
    static unsigned char sub_tick_count = 0;
    if (++sub_tick_count >= 20) {      // 每20ms扫描一次按键
        sub_tick_count = 0;
        key_scan_flag = 1;             // 放置标志位
    }
}

void Key_Scan(void)
{
    static unsigned char press_tick_count = 0;
    if (key_scan_flag) {
        key_scan_flag = 0;             // 清除标志位

        if (!key_down) {               // 未按下
            if        (P54 == 0) {
                key_num = 0;
                key_down = 1;
                key_click = 0;
                key_long = 0;
            } else if (P55 == 0) {
                key_num = 1;
                key_down = 1;
                key_click = 0;
                key_long = 0;
            }
        } else if (!key_long_down) {   // 按下未触发长按
            if ((P54 == 0) || (P55 == 0)) {
                // 等待500ms触发长按
                if (++press_tick_count >= 25) {
                    press_tick_count = 0;
                    key_long_down = 1;
                    key_long = 1;
                }
            } else {
                // 松开触发单击
                press_tick_count = 0;
                key_down = 0;
                key_click = 1;
            }
        } else {                        // 已触发长按
            if ((P54 == 0) || (P55 == 0)) {
                // 每200ms触发一次长按步进
                if (++press_tick_count >= 10) {
                    press_tick_count = 0;
                    key_repeat = 1;
                }
            } else {
                // 松开重置状态
                press_tick_count = 0;
                key_down = 0;
                key_long_down = 0;
                key_repeat = 0;
            }
        }
    }
}
