#include "stc8g.h"
#include "serial_screen.h"
#include "menu.h"
#include "menu_config_generated.h"
#include "menu_modify.h"
#include "parameter.h"
#include "ssd1306.h"
#include "uart.h"

#define SCREEN_LINE_MAX       63
#define MEASURE_ROWS          7
#define MEASURE_COLUMNS       21

static bit measurement_page = 0;
static bit rx_discard = 0;
static bit rx_pending_cr = 0;
static unsigned char rx_length = 0;
static unsigned char measurement_count = 0;
static char xdata rx_line[SCREEN_LINE_MAX + 1];
static char xdata measurement_lines[MEASURE_ROWS][MEASURE_COLUMNS + 1];
static MenuItem *measurement_return_item;

static void Measurement_Clear(void)
{
    unsigned char row;
    unsigned char column;
    for (row = 0; row < MEASURE_ROWS; row++) {
        for (column = 0; column < MEASURE_COLUMNS; column++)
            measurement_lines[row][column] = ' ';
        measurement_lines[row][MEASURE_COLUMNS] = '\0';
    }
    measurement_count = 0;
}

static void Measurement_Render(void)
{
    unsigned char row;
    SSD1306_StartLine(0);
    for (row = 0; row < MEASURE_ROWS; row++)
        SSD1306_ShowString(row, 0, measurement_lines[row], 0xFF);
    SSD1306_ShowString(7, 0, "                     ", 0xFF);
}

static void Measurement_Append(char xdata *text)
{
    unsigned char row;
    unsigned char column;

    if (measurement_count < MEASURE_ROWS) {
        row = measurement_count++;
    } else {
        for (row = 0; row < MEASURE_ROWS - 1; row++)
            for (column = 0; column <= MEASURE_COLUMNS; column++)
                measurement_lines[row][column] = measurement_lines[row + 1][column];
        row = MEASURE_ROWS - 1;
    }
    for (column = 0; column < MEASURE_COLUMNS && text[column]; column++)
        measurement_lines[row][column] = text[column];
    while (column < MEASURE_COLUMNS) measurement_lines[row][column++] = ' ';
    measurement_lines[row][MEASURE_COLUMNS] = '\0';
    if (measurement_page) Measurement_Render();
}

static bit LineEquals(const char code *command)
{
    unsigned char index = 0;
    while (command[index] && rx_line[index] == command[index]) index++;
    return command[index] == '\0' && rx_line[index] == '\0';
}

static bit LinePrefix(const char code *prefix, unsigned char *length)
{
    unsigned char index = 0;
    while (prefix[index] && rx_line[index] == prefix[index]) index++;
    if (prefix[index]) return 0;
    *length = index;
    return 1;
}

static bit LinePrintable(void)
{
    unsigned char index;
    for (index = 0; index < rx_length; index++)
        if (rx_line[index] < 0x20 || rx_line[index] > 0x7E) return 0;
    return 1;
}

static void Screen_OpenMeasurementHost(void)
{
    measurement_page = 1;
    measurement_return_item = GENERATED_MENU_ROOT;
    Menu_Modify_Cancel();
    Measurement_Render();
}

static void Screen_OpenMenuHost(void)
{
    measurement_page = 0;
    Menu_Modify_Cancel();
    Menu_GotoRoot();
}

static void Screen_HandleLine(void)
{
    unsigned char prefix_length;

    rx_line[rx_length] = '\0';
    if (!LinePrintable()) return;
    if (LineEquals("page menu")) {
        Screen_OpenMenuHost();
    } else if (LineEquals("page measure")) {
        Screen_OpenMeasurementHost();
    } else if (LineEquals("reset")) {
        Parameters_ResetBusiness();
        if (!measurement_page) {
            Menu_Modify_Cancel();
            Menu_FullRender();
        }
    } else if (LinePrefix("refresh ", &prefix_length)) {
        Measurement_Clear();
        Measurement_Append(rx_line + prefix_length);
    } else if (LinePrefix("append ", &prefix_length)) {
        Measurement_Append(rx_line + prefix_length);
    }
}

static void Screen_PushByte(unsigned char value)
{
    if (value == '\n') {
        if (!rx_discard) Screen_HandleLine();
        rx_length = 0;
        rx_discard = 0;
        rx_pending_cr = 0;
        return;
    }
    if (rx_discard) return;
    if (rx_pending_cr) {
        rx_discard = 1;
        return;
    }
    if (value == '\r') {
        rx_pending_cr = 1;
        return;
    }
    if (rx_length >= SCREEN_LINE_MAX) {
        rx_discard = 1;
        return;
    }
    rx_line[rx_length++] = value;
}

static void Screen_DiscardRxLine(void)
{
    UART_ClearRxBuffer();
    rx_length = 0;
    rx_discard = 1;
    rx_pending_cr = 0;
}

void Screen_Init(void)
{
    measurement_page = 0;
    measurement_return_item = GENERATED_MENU_ROOT;
    Measurement_Clear();
}

void Screen_Task(void)
{
    unsigned char value;
    if (UART_TakeRxOverflow()) Screen_DiscardRxLine();
    while (UART_ReceiveByte(&value, 0)) {
        if (UART_TakeRxOverflow()) {
            Screen_DiscardRxLine();
            continue;
        }
        Screen_PushByte(value);
    }
    if (UART_TakeRxOverflow()) Screen_DiscardRxLine();
}

bit Screen_IsMeasurement(void)
{
    return measurement_page;
}

void Screen_OpenMeasurementLocal(void)
{
    measurement_return_item = CurrentItem;
    measurement_page = 1;
    Menu_RenderCancel();
    Measurement_Render();
}

void Screen_ReturnToMenu(void)
{
    measurement_page = 0;
    Menu_Goto(measurement_return_item);
}

void Screen_SendCommandCode(const char code *command)
{
    UART_SendCodeString(command);
    UART_SendCRLF();
}
