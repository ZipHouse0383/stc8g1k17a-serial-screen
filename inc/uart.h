#ifndef __UART_H__
#define __UART_H__

#include "stc8g.h"

#define UART_BAUD_RATE      9600
#define UART_RX_BUF_SIZE    32

void UART_Init(void);

void UART_SendByte(unsigned char dat);

void UART_SendString(char *text);

void UART_SendCodeString(const char code *text);

void UART_SendCRLF(void);

void UART_ClearRxBuffer(void);

bit UART_TakeRxOverflow(void);

unsigned char UART_ReceiveByte(unsigned char *dat, unsigned int timeout_ms);

#endif
