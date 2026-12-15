#ifndef __KEY_H__
#define __KEY_H__

#include "stc8g.h"

extern volatile bit key_scan_flag;

extern bit key_num;
extern bit key_click;
extern bit key_long;
extern bit key_repeat;


void Key_Init(void);

void Key_Tick(void);

void Key_Scan(void);


#endif
