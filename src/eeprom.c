#include "stc8g.h"
#include "system_clock.h"

#define IAP_OFFSET      0x4000                  // EEPROM地址偏移

unsigned char EEPROM_Read(const int addr)
{
    return *(unsigned char code *)(addr + IAP_OFFSET);   // 使用MOVC读取数据
}

void EEPROM_WriteByte(const int addr, const char byte)
{
    bit ea_backup;

    IAP_CONTR = 0x80;                           // 使能IAP
    IAP_TPS = SYSTEM_CLOCK_MHZ;                 // 设置IAP等待参数
    IAP_CMD = 2;                                // 设置IAP写命令
    IAP_ADDRL = addr;                           // 设置IAP低地址
    IAP_ADDRH = addr >> 8;                      // 设置IAP高地址
    IAP_DATA = byte;                            // 写IAP数据
    ea_backup = EA;                             // 保存全局中断状态
    EA = 0;                                     // 关闭总中断，保护写触发命令
    IAP_TRIG = 0x5a;                            // 写触发命令(0x5a)
    IAP_TRIG = 0xa5;                            // 写触发命令(0xa5)
    EA = ea_backup;                             // 恢复总中断状态
    IAP_CONTR = 0;                              // 关闭IAP功能
}

void EEPROM_WriteArray(const int addr, const char *arr, const unsigned char size)
{
    unsigned char i = 0;
    bit ea_backup;

    IAP_CONTR = 0x80;                           // 使能IAP
    IAP_TPS = SYSTEM_CLOCK_MHZ;                 // 设置IAP等待参数
    IAP_CMD = 2;                                // 设置IAP写命令
    while (i < size) {
        IAP_ADDRL = addr + i;                   // 设置IAP地址
        IAP_ADDRH = (addr + i) >> 8;
        IAP_DATA = arr[i];                      // 写IAP数据
        ea_backup = EA;                         // 保存全局中断状态
        EA = 0;                                 // 关闭总中断，保护写触发命令
        IAP_TRIG = 0x5a;                        // 写触发命令(0x5a)
        IAP_TRIG = 0xa5;                        // 写触发命令(0xa5)
        EA = ea_backup;                         // 恢复总中断状态
        i++;
    }
    IAP_CONTR = 0;                              // 关闭IAP功能
}

void EEPROM_Erase(const int addr)
{
    bit ea_backup;

    IAP_CONTR = 0x80;                           // 使能IAP
    IAP_TPS = SYSTEM_CLOCK_MHZ;                 // 设置IAP等待参数
    IAP_CMD = 3;                                // 设置IAP擦除命令
    IAP_ADDRL = addr;                           // 设置IAP低地址
    IAP_ADDRH = addr >> 8;                      // 设置IAP高地址
    ea_backup = EA;                             // 保存全局中断状态
    EA = 0;                                     // 关闭总中断，保护写触发命令
    IAP_TRIG = 0x5a;                            // 写触发命令(0x5a)
    IAP_TRIG = 0xa5;                            // 写触发命令(0xa5)
    EA = ea_backup;                             // 恢复总中断状态
    IAP_CONTR = 0;                              // 关闭IAP功能
}
