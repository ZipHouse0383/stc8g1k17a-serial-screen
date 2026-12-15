#ifndef __FILESYSTEM_H__
#define __FILESYSTEM_H__


#include "eeprom.h"

extern char file_buffer[4];

void FS_GC(void);

void FS_Init(void);

void FS_WriteValue(unsigned char label, unsigned char size);

unsigned char FS_ReadValue(unsigned char label, unsigned char size);


#endif
