#include "stc8g.h"
#include "systick.h"
#include "system_clock.h"
#include "uart.h"

#define UART_TIMER1_RELOAD  (65536UL - (SYSTEM_CLOCK_HZ / UART_BAUD_RATE / 4UL))
#define UART_BUFFER_MASK    (UART_RX_BUF_SIZE - 1)

static volatile bit uart_tx_busy = 0;
static volatile unsigned char uart_rx_write = 0;
static volatile unsigned char uart_rx_read = 0;
static volatile unsigned char uart_rx_count = 0;
static volatile bit uart_rx_overflow = 0;
static volatile unsigned char idata uart_rx_buffer[UART_RX_BUF_SIZE];

static unsigned char UART_PopByte(unsigned char *dat)
{
    bit ea_backup;

    if (uart_rx_count == 0) {
        return 0;
    }

    ea_backup = EA;
    EA = 0;

    if (uart_rx_count == 0) {
        EA = ea_backup;
        return 0;
    }

    *dat = uart_rx_buffer[uart_rx_read];
    uart_rx_read = (uart_rx_read + 1) & UART_BUFFER_MASK;
    uart_rx_count--;

    EA = ea_backup;
    return 1;
}

void UART_Init(void)
{
    uart_tx_busy = 0;
    UART_ClearRxBuffer();

    P3M1 &= ~((1 << 0) | (1 << 1));
    P3M0 &= ~((1 << 0) | (1 << 1));

    SCON = 0x50;

    AUXR |= 0x40;
    TMOD &= 0x0F;
    TL1 = (unsigned char)UART_TIMER1_RELOAD;
    TH1 = (unsigned char)(UART_TIMER1_RELOAD >> 8);
    TF1 = 0;
    TR1 = 1;

    ES = 1;
}

void UART_SendByte(unsigned char dat)
{
    while (uart_tx_busy);
    uart_tx_busy = 1;
    TI = 0;
    SBUF = dat;
}

void UART_ClearRxBuffer(void)
{
    bit ea_backup;

    ea_backup = EA;
    EA = 0;

    uart_rx_write = 0;
    uart_rx_read = 0;
    uart_rx_count = 0;
    uart_rx_overflow = 0;

    EA = ea_backup;
}

bit UART_TakeRxOverflow(void)
{
    bit overflow;
    bit ea_backup;

    ea_backup = EA;
    EA = 0;
    overflow = uart_rx_overflow;
    uart_rx_overflow = 0;
    EA = ea_backup;
    return overflow;
}

unsigned char UART_ReceiveByte(unsigned char *dat, unsigned int timeout_ms)
{
    unsigned int start_ms;

    if (dat == 0) {
        return 0;
    }

    if (UART_PopByte(dat)) {
        return 1;
    }

    start_ms = SysTick_GetMs();
    while ((unsigned int)(SysTick_GetMs() - start_ms) < timeout_ms) {
        if (UART_PopByte(dat)) {
            return 1;
        }
    }

    return 0;
}

void UART_ISR(void) interrupt 4
{
    unsigned char dat;

    if (TI) {
        TI = 0;
        uart_tx_busy = 0;
    }

    if (RI) {
        RI = 0;
        dat = SBUF;

        if (uart_rx_count < UART_RX_BUF_SIZE) {
            uart_rx_buffer[uart_rx_write] = dat;
            uart_rx_write = (uart_rx_write + 1) & UART_BUFFER_MASK;
            uart_rx_count++;
        } else {
            uart_rx_overflow = 1;
        }
    }
}

void UART_SendString(char *text)
{
    while (*text) UART_SendByte(*text++);
}

void UART_SendCodeString(const char code *text)
{
    while (*text) UART_SendByte(*text++);
}

void UART_SendCRLF(void)
{
    UART_SendByte('\r');
    UART_SendByte('\n');
}
