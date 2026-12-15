#include "menu.h"
#include "menu_config_generated.h"

MenuItem *CurrentItem;

void Menu_Init(MenuItem *root)
{
    CurrentItem = root;
}

void Menu_Down(void)
{
    unsigned char pages = 1;
    if (CurrentItem->Next) {
        CurrentItem = CurrentItem->Next;
        if (CurrentItem->Type == MENU_ITEM_END) {
            CurrentItem = CurrentItem->Next;
            pages = 2;
        }
        Menu_ScrollCMD(pages);
    }
}

void Menu_Enter(void)
{
    if (CurrentItem->Child) {
        CurrentItem = CurrentItem->Child;
        Menu_FullRender();
    } else if (CurrentItem->Action) {
        CurrentItem->Action();
    }
}

void Menu_Goto(MenuItem *item)
{
    CurrentItem = item;
    Menu_FullRender();
}

void Menu_GotoRoot(void)
{
    Menu_Goto(GENERATED_MENU_ROOT);
}

void Menu_Return(void)
{
    if (CurrentItem->Parent) {
        CurrentItem = CurrentItem->Parent;
        Menu_FullRender();
    }
}
