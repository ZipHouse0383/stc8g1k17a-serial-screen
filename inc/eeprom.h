#ifndef __EEPROM_H__
#define __EEPROM_H__


unsigned char EEPROM_Read(const int addr);

void EEPROM_WriteByte(const int addr, const char byte);

void EEPROM_WriteArray(const int addr, const char *arr, const unsigned char size);

void EEPROM_Erase(const int addr);


#endif
