#include "stc8g.h"
#include "parameter.h"
#include "menu_config_generated.h"
#include "filesystem.h"
#include "menu_modify.h"
#include "menu_render.h"
#include "ssd1306.h"
#include "uart.h"

static unsigned char xdata parameter_values[PARAMETER_STORAGE_COUNT][4];

static unsigned char Parameter_Size(unsigned char type)
{
    return (type == PARAM_TYPE_INT16) ? 2 : 4;
}

static void CopyFromCode(unsigned char *destination, const unsigned char code *source, unsigned char size)
{
    unsigned char i;
    for (i = 0; i < size; i++) destination[i] = source[i];
}

static void CopyBytes(unsigned char *destination, unsigned char *source, unsigned char size)
{
    unsigned char i;
    for (i = 0; i < size; i++) destination[i] = source[i];
}

static long ReadInteger(unsigned char type, unsigned char *value)
{
    if (type == PARAM_TYPE_INT16) return *(int *)value;
    return *(long *)value;
}

static long ReadCodeInteger(unsigned char type, const unsigned char code *value)
{
    unsigned char value_buffer[4];
    CopyFromCode(value_buffer, value, Parameter_Size(type));
    return ReadInteger(type, value_buffer);
}

static float ReadFloat(unsigned char *value)
{
    return *(float *)value;
}

static float ReadCodeFloat(const unsigned char code *value)
{
    unsigned char value_buffer[4];
    CopyFromCode(value_buffer, value, 4);
    return *(float *)value_buffer;
}

static void Parameter_Clamp(unsigned char index, unsigned char *value)
{
    ParameterDef code *definition = &Generated_ParameterDefs[index];
    long integer_value;
    float float_value;

    if (definition->Type == PARAM_TYPE_FLOAT32) {
        float_value = ReadFloat(value);
        if ((definition->Flags & PARAM_FLAG_HAS_MIN) &&
            float_value < ReadCodeFloat(definition->MinValue)) {
            CopyFromCode(value, definition->MinValue, 4);
        } else if ((definition->Flags & PARAM_FLAG_HAS_MAX) &&
                   float_value > ReadCodeFloat(definition->MaxValue)) {
            CopyFromCode(value, definition->MaxValue, 4);
        }
        return;
    }

    integer_value = ReadInteger(definition->Type, value);
    if ((definition->Flags & PARAM_FLAG_HAS_MIN) &&
        integer_value < ReadCodeInteger(definition->Type, definition->MinValue)) {
        CopyFromCode(value, definition->MinValue, Parameter_Size(definition->Type));
    } else if ((definition->Flags & PARAM_FLAG_HAS_MAX) &&
               integer_value > ReadCodeInteger(definition->Type, definition->MaxValue)) {
        CopyFromCode(value, definition->MaxValue, Parameter_Size(definition->Type));
    }
}

static char *FormatInteger(long value)
{
    unsigned long magnitude;
    unsigned char position = 15;

    modify_buffer[position] = '\0';
    if (value < 0) magnitude = (unsigned long)(-(value + 1)) + 1;
    else magnitude = (unsigned long)value;
    do {
        modify_buffer[--position] = (magnitude % 10) + '0';
        magnitude /= 10;
    } while (magnitude);
    if (value < 0) modify_buffer[--position] = '-';
    return &modify_buffer[position];
}

static char *FormatFloat(float value)
{
    signed char exponent = 0;
    unsigned char position;

    modify_buffer[0] = '+';
    if (value < 0.0f) {
        modify_buffer[0] = '-';
        value = -value;
    }
    if (value >= 10.0f) while (value >= 10.0f) { value /= 10.0f; exponent++; }
    else if (value > 0.0f) while (value < 1.0f) { value *= 10.0f; exponent--; }
    modify_buffer[1] = (unsigned char)value + '0';
    value -= (unsigned char)value;
    modify_buffer[2] = '.';
    for (position = 3; position <= 10; position++) {
        value *= 10.0f;
        modify_buffer[position] = (unsigned char)value + '0';
        value -= (unsigned char)value;
    }
    modify_buffer[11] = 'e';
    modify_buffer[12] = '+';
    if (exponent < 0) {
        modify_buffer[12] = '-';
        exponent = -exponent;
    }
    modify_buffer[13] = exponent / 10 + '0';
    modify_buffer[14] = exponent % 10 + '0';
    modify_buffer[15] = '\0';
    return modify_buffer;
}

static void Parameter_Send(unsigned char index)
{
    ParameterDef code *definition = &Generated_ParameterDefs[index];
    char *text;

    UART_SendCodeString(definition->Key);
    UART_SendByte(' ');
    if (definition->Type == PARAM_TYPE_FLOAT32)
        text = FormatFloat(*(float xdata *)parameter_values[index]);
    else
        text = FormatInteger(ReadInteger(definition->Type, parameter_values[index]));
    UART_SendString(text);
    UART_SendCRLF();
}

static void Parameter_ApplyLocal(unsigned char index)
{
    ParameterDef code *definition = &Generated_ParameterDefs[index];
    // 本地处理器的参数均为 int16，取低字节值
    unsigned char value = (unsigned char)ReadInteger(definition->Type, parameter_values[index]);

    switch (definition->Handler) {
    case PARAM_HANDLER_OLED_CONTRAST:  SSD1306_ApplyContrast(value); break;
    case PARAM_HANDLER_OLED_OSCFREQ:   SSD1306_ApplyOscFreq(value); break;
    case PARAM_HANDLER_OLED_INVERSE:   SSD1306_ApplyInverse(value); break;
    case PARAM_HANDLER_OLED_PAGE8MASK: SSD1306_ApplyPage8Mask(value); break;
    case PARAM_HANDLER_ANIMATION_FACTOR: Menu_SetAnimationFactor(value); break;
    case PARAM_HANDLER_FRAME_INTERVAL:   Menu_SetFrameInterval(value); break;
    }
}

void Parameters_Init(void)
{
    unsigned char index;
    unsigned char size;
    ParameterDef code *definition;

    for (index = 0; index < PARAMETER_COUNT; index++) {
        definition = &Generated_ParameterDefs[index];
        size = Parameter_Size(definition->Type);
        CopyFromCode(parameter_values[index], definition->DefaultValue, size);
        if (definition->Flags & PARAM_FLAG_PERSIST) {
            if (FS_ReadValue(definition->StorageLabel, size)) {
                CopyBytes(parameter_values[index], (unsigned char *)file_buffer, size);
                Parameter_Clamp(index, parameter_values[index]);
            } else {
                CopyBytes((unsigned char *)file_buffer, parameter_values[index], size);
                FS_WriteValue(definition->StorageLabel, size);
            }
        }
    }
}

void Parameters_Read(unsigned char index, unsigned char *destination)
{
    CopyBytes(destination, parameter_values[index], Parameter_Size(Generated_ParameterDefs[index].Type));
}

void Parameters_Commit(unsigned char index, unsigned char *source)
{
    ParameterDef code *definition = &Generated_ParameterDefs[index];
    unsigned char size = Parameter_Size(definition->Type);

    Parameter_Clamp(index, source);
    CopyBytes(parameter_values[index], source, size);
    if (definition->Flags & PARAM_FLAG_PERSIST) {
        CopyBytes((unsigned char *)file_buffer, source, size);
        FS_WriteValue(definition->StorageLabel, size);
    }
    if (definition->Target == PARAM_TARGET_LOCAL) Parameter_ApplyLocal(index);
    else Parameter_Send(index);
}

void Parameters_ResetBusiness(void)
{
    unsigned char index;
    unsigned char size;
    ParameterDef code *definition;

    for (index = 0; index < PARAMETER_COUNT; index++) {
        definition = &Generated_ParameterDefs[index];
        if (definition->Target != PARAM_TARGET_HOST) continue;
        size = Parameter_Size(definition->Type);
        CopyFromCode(parameter_values[index], definition->DefaultValue, size);
        if (definition->Flags & PARAM_FLAG_PERSIST) {
            CopyBytes((unsigned char *)file_buffer, parameter_values[index], size);
            FS_WriteValue(definition->StorageLabel, size);
        }
    }
}

void Parameters_ApplyAllLocal(void)
{
    unsigned char index;
    for (index = 0; index < PARAMETER_COUNT; index++) {
        if (Generated_ParameterDefs[index].Target == PARAM_TARGET_LOCAL)
            Parameter_ApplyLocal(index);
    }
}

unsigned char Parameters_GetType(unsigned char index)
{
    return Generated_ParameterDefs[index].Type;
}
