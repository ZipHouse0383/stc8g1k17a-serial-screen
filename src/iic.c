#include "stc8g.h"
#include "iic.h"

static void I2C_WaitDone(void)
{
    while (!(I2CMSST & 0x40));        // 等待I2C命令完成
    I2CMSST &= ~0x40;                 // 清零命令完成标志位
}

void I2C_Init(void)
{
    // 配置IIC引脚为开漏输出
    P3M0 |= ((1 << 2) | (1 << 3));
    P3M1 |= ((1 << 2) | (1 << 3));
    P_SW2 &= ~((1 << 4) | (1 << 5));  // 将I2C引脚设置为P3.2和P3.3

    // 配置I2C配置寄存器
    P_SW2 |= (1 << 7);                // 启用访问扩展特殊功能寄存器
    I2CCFG = 0xC2;                    // I2C总线速度375KHz @ 6MHz
    I2CMSCR = 0x00;                   // 选择主机模式 禁用中断
    I2CMSAUX = 0x01;                  // 启用自动发送
    P_SW2 &= ~(1 << 7);               // 禁用访问扩展特殊功能寄存器
}

void I2C_Start(void)
{
    P_SW2 |= (1 << 7);                // 启用访问扩展特殊功能寄存器
    I2CMSCR = 0x01;                   // 发送START信号
    P_SW2 &= ~(1 << 7);               // 禁用访问扩展特殊功能寄存器
}

void I2C_Stop(void)
{
    P_SW2 |= (1 << 7);                // 启用访问扩展特殊功能寄存器
    I2C_WaitDone();                   // 等待上一个操作完成
    I2CMSCR = 0x06;                   // 发送STOP信号
    I2C_WaitDone();                   // 等待STOP信号完成
    P_SW2 &= ~(1 << 7);               // 禁用访问扩展特殊功能寄存器
}

void I2C_WriteByte(unsigned char byte)
{
    P_SW2 |= (1 << 7);                // 启用访问扩展特殊功能寄存器
    I2C_WaitDone();                   // 等待上一个操作完成
    I2CTXD = byte;                    // 写入数据到数据寄存器
    P_SW2 &= ~(1 << 7);               // 禁用访问扩展特殊功能寄存器
}

void I2C_SendArray(unsigned char* arr, unsigned char len)
{
    unsigned char i;
    P_SW2 |= (1 << 7);                // 启用访问扩展特殊功能寄存器
    for (i = 0; i < len; i++)
    {
        while (!(I2CMSST & 0x40));    // 等待上一个操作完成
        I2CMSST &= ~0x40;

        I2CTXD = arr[i];              // 写入数据到数据寄存器
    }
    P_SW2 &= ~(1 << 7);               // 禁用访问扩展特殊功能寄存器
}

