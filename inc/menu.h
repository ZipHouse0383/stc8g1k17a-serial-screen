#ifndef __MENU_H__
#define __MENU_H__


#include "menu_item.h"
#include "menu_render.h"
#include "menu_modify.h"

extern MenuItem *CurrentItem;

void Menu_Init(MenuItem *root);

void Menu_Down(void);

void Menu_Enter(void);

void Menu_Return(void);

void Menu_Goto(MenuItem *item);

void Menu_GotoRoot(void);


#endif
