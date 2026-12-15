#ifndef __MENU_ITEM_H__
#define __MENU_ITEM_H__

#include "stc8g.h"

#define MENU_ITEM_SUBMENU       0
#define MENU_ITEM_NUMERIC       1
#define MENU_ITEM_TEXT          2
#define MENU_ITEM_BUTTON        3
#define MENU_ITEM_MEASUREMENT   4
#define MENU_ITEM_END           5

typedef struct MenuItem {
    const char code *Text;                 // 菜单文本
    struct MenuItem code *Parent;          // 父节点
    struct MenuItem code *Child;           // 子节点
    struct MenuItem code *Next;            // 下一个同级节点
    struct MenuItem code *Prev;            // 上一个同级节点
    unsigned char Type;                    // 项目类型
    void (*Action)(void);                  // 确认键触发函数
} MenuItem;


#endif
