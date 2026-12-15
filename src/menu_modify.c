#include "stc8g.h"
#include "filesystem.h"
#include "menu.h"
#include "parameter.h"

bit modifying = 0;
char modify_buffer[16];
unsigned char modify_pos;
static unsigned char modifying_index;
static void (*modify_apply_fn)(void);

static void Menu_Modify_int16(void)
{
    int value = *(int *)file_buffer;
    unsigned int magnitude;

    if (value < 0) magnitude = (unsigned int)(-(value + 1)) + 1;
    else magnitude = (unsigned int)value;
    modify_pos = 15;
    modify_buffer[modify_pos] = '\0';
    do {
        modify_buffer[--modify_pos] = (magnitude % 10) + '0';
        magnitude /= 10;
    } while (magnitude);
    while (modify_pos > 1) modify_buffer[--modify_pos] = '0';
    modify_buffer[--modify_pos] = (value < 0) ? '-' : '+';
    modify_apply_fn = Menu_Modify_Apply_int16;
}

static void Menu_Modify_int32(void)
{
    long value = *(long *)file_buffer;
    unsigned long magnitude;

    if (value < 0) magnitude = (unsigned long)(-(value + 1)) + 1;
    else magnitude = (unsigned long)value;
    modify_pos = 15;
    modify_buffer[modify_pos] = '\0';
    do {
        modify_buffer[--modify_pos] = (magnitude % 10) + '0';
        magnitude /= 10;
    } while (magnitude);
    while (modify_pos > 1) modify_buffer[--modify_pos] = '0';
    modify_buffer[--modify_pos] = (value < 0) ? '-' : '+';
    modify_apply_fn = Menu_Modify_Apply_int32;
}

static void Menu_Modify_float32(void)
{
    float value = *(float *)file_buffer;
    signed char exponent = 0;

    modify_buffer[0] = '+';
    if (value < 0.0f) { modify_buffer[0] = '-'; value = -value; }
    if (value >= 10.0f) while (value >= 10.0f) { value /= 10.0f; exponent++; }
    else if (value > 0.0f) while (value < 1.0f) { value *= 10.0f; exponent--; }
    modify_buffer[1] = (unsigned char)value + '0';
    value -= (unsigned char)value;
    modify_buffer[2] = '.';
    for (modify_pos = 3; modify_pos <= 10; modify_pos++) {
        value *= 10.0f;
        modify_buffer[modify_pos] = (unsigned char)value + '0';
        value -= (unsigned char)value;
    }
    modify_buffer[11] = 'e';
    modify_buffer[12] = '+';
    if (exponent < 0) { modify_buffer[12] = '-'; exponent = -exponent; }
    modify_buffer[13] = exponent / 10 + '0';
    modify_buffer[14] = exponent % 10 + '0';
    modify_buffer[15] = '\0';
    modify_pos = 0; // 初始光标定位在符号位
    modify_apply_fn = Menu_Modify_Apply_float32;
}

void Menu_Modify_Start(unsigned char parameter_index)
{
    modifying_index = parameter_index;
    Parameters_Read(parameter_index, (unsigned char *)file_buffer);
    modifying = 1;
    if (Parameters_GetType(parameter_index) == PARAM_TYPE_INT16) Menu_Modify_int16();
    else if (Parameters_GetType(parameter_index) == PARAM_TYPE_INT32) Menu_Modify_int32();
    else Menu_Modify_float32();
    Menu_SlideCMD(1);
}

void Menu_Modify_Apply_int16(void)
{
    long value = 0;
    for (modify_pos = 1; modify_pos < 15; modify_pos++) {
        if (value > 3276L) { value = 32768L; break; }
        value = value * 10 + (modify_buffer[modify_pos] - '0');
    }
    if (modify_buffer[0] == '-') value = -value;
    if (value > 32767L) value = 32767L;
    else if (value < -32768L) value = -32768L;
    *(int *)file_buffer = (int)value;
}

void Menu_Modify_Apply_int32(void)
{
    unsigned long value = 0;
    unsigned char digit;
    for (modify_pos = 1; modify_pos < 15; modify_pos++) {
        digit = modify_buffer[modify_pos] - '0';
        if (value > 429496729UL ||
            (value == 429496729UL && digit > 5)) {
            value = 0xFFFFFFFFUL;
            break;
        }
        value = value * 10 + digit;
    }
    if (modify_buffer[0] == '-')
        *(long *)file_buffer = (value > 2147483648UL) ? (-2147483647L - 1) : -(long)value;
    else
        *(long *)file_buffer = (value > 2147483647UL) ? 2147483647L : (long)value;
}

void Menu_Modify_Apply_float32(void)
{
    float value = 0.0f;
    signed char exponent;

    for (modify_pos = 1; modify_pos <= 10; modify_pos++) {
        if (modify_pos == 2) continue;
        value = value * 10.0f + (modify_buffer[modify_pos] - '0');
    }
    exponent = (modify_buffer[13] - '0') * 10 + (modify_buffer[14] - '0');
    if (modify_buffer[12] == '-') exponent = -exponent;
    exponent -= 8;
    while (exponent > 0) { value *= 10.0f; exponent--; }
    while (exponent < 0) { value /= 10.0f; exponent++; }
    if (modify_buffer[0] == '-') value = -value;
    *(float *)file_buffer = value;
}

void Menu_Modify_Move(void)
{
    do {
        modify_pos = (modify_pos + 14) % 15;
    } while (modify_buffer[modify_pos] == '.' || modify_buffer[modify_pos] == 'e');
}

void Menu_Modify_Shift(void)
{
    if (modify_buffer[modify_pos] == '.' || modify_buffer[modify_pos] == 'e') return;
    if (modify_buffer[modify_pos] == '-') { modify_buffer[modify_pos] = '+'; return; }
    if (modify_buffer[modify_pos] == '+') { modify_buffer[modify_pos] = '-'; return; }
    if (modify_buffer[modify_pos] == '9') modify_buffer[modify_pos] = '0';
    else modify_buffer[modify_pos]++;
}

void Menu_Modify_Apply(void)
{
    modify_apply_fn();
    Parameters_Commit(modifying_index, (unsigned char *)file_buffer);
    Menu_SlideCMD(0);
}

void Menu_Modify_Cancel(void)
{
    modifying = 0;
    Menu_RenderCancel();
}
