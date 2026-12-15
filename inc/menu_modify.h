#ifndef __MENU_MODIFY_H__
#define __MENU_MODIFY_H__

#include "stc8g.h"

extern char modify_buffer[16];
extern bit modifying;
extern unsigned char modify_pos;

void Menu_Modify_Start(unsigned char parameter_index);
void Menu_Modify_Apply_int16(void);
void Menu_Modify_Apply_int32(void);
void Menu_Modify_Apply_float32(void);

void Menu_Modify_Move(void);
void Menu_Modify_Shift(void);
void Menu_Modify_Apply(void);
void Menu_Modify_Cancel(void);

#endif
