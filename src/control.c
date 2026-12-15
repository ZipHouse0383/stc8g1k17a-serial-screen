#include "control.h"

#include "key.h"
#include "menu.h"
#include "menu_modify.h"
#include "menu_render.h"
#include "serial_screen.h"

void Control_Handle(void)
{
    if (Screen_IsMeasurement()) {
        if (key_num == 1 && key_long) {
            key_long = 0;
            Screen_ReturnToMenu();
        }
        key_click = 0;
        key_repeat = 0;
        return;
    }

    if (render_busy) return; // 渲染动画时禁用输入

    if (!modifying) {
        // 菜单浏览模式
        if (key_num == 0) {
            // 短按下一项，长按步进下一项
            if (key_click) {
                key_click = 0;
                Menu_Down();
            }
            if (key_repeat) {
                key_repeat = 0;
                Menu_Down();
            }
        } else {
            // 短按进入，长按返回
            if (key_click) {
                key_click = 0;
                Menu_Enter();
            }
            if (key_long) {
                key_long = 0;
                Menu_Return();
            }
        }
    } else {
        // 修改模式
        if (key_num == 0) {
            // 长按移位，短按确认
            if (key_click) {
                key_click = 0;
                Menu_Modify_Apply();
            }
            if (key_repeat) {
                key_repeat = 0;
                Menu_Modify_Move();
            }
        } else {
            // 短按递增，长按步进递增（循环）
            if (key_click) {
                key_click = 0;
                Menu_Modify_Shift();
            }
            if (key_repeat) {
                key_repeat = 0;
                Menu_Modify_Shift();
            }
        }
    }
}
