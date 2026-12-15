# ifndef __MENU_RENDER_H__
# define __MENU_RENDER_H__

#include "stc8g.h"

extern volatile bit render_flag;
extern bit render_busy;

void Menu_Render(void);

void Menu_FullRender(void);

void Menu_Tick(void);

void Menu_ScrollCMD(unsigned char page);

void Menu_SlideCMD(unsigned char enter);

void Menu_RenderCancel(void);

void Menu_SetAnimationFactor(unsigned char value);

void Menu_SetFrameInterval(unsigned char value);

# endif
