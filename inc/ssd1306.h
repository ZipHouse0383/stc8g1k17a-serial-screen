#ifndef __SSD1306_H__
#define __SSD1306_H__

#include "stc8g.h"

extern unsigned char code OLED_F6x8[][6];

void SSD1306_Init(void);

void SSD1306_Clear(void);

void SSD1306_ShowString(unsigned char page, unsigned char column, const char* str, unsigned char reverse_pos);

void SSD1306_StartLine(unsigned char line);

void SSD1306_ShowPageBuffer(unsigned char page, unsigned char* buffer);

void SSD1306_ApplyContrast(unsigned char value);

void SSD1306_ApplyOscFreq(unsigned char value);

void SSD1306_ApplyInverse(unsigned char value);

void SSD1306_ApplyPage8Mask(unsigned char value);

#endif
