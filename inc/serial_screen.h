#ifndef __SERIAL_SCREEN_H__
#define __SERIAL_SCREEN_H__

#include "stc8g.h"

void Screen_Init(void);
void Screen_Task(void);
bit Screen_IsMeasurement(void);
void Screen_OpenMeasurementLocal(void);
void Screen_ReturnToMenu(void);
void Screen_SendCommandCode(const char code *command);

#endif
