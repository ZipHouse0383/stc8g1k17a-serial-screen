#ifndef __PARAMETER_H__
#define __PARAMETER_H__

#include "stc8g.h"

#define PARAM_TYPE_INT16       0
#define PARAM_TYPE_INT32       1
#define PARAM_TYPE_FLOAT32     2

#define PARAM_TARGET_HOST      0
#define PARAM_TARGET_LOCAL     1

#define PARAM_FLAG_PERSIST     0x01
#define PARAM_FLAG_HAS_MIN     0x02
#define PARAM_FLAG_HAS_MAX     0x04

#define PARAM_HANDLER_NONE             0
#define PARAM_HANDLER_OLED_CONTRAST    1
#define PARAM_HANDLER_OLED_OSCFREQ     2
#define PARAM_HANDLER_OLED_INVERSE     3
#define PARAM_HANDLER_OLED_PAGE8MASK   4
#define PARAM_HANDLER_ANIMATION_FACTOR 5
#define PARAM_HANDLER_FRAME_INTERVAL   6

typedef struct {
    unsigned char Type;
    unsigned char Target;
    unsigned char Flags;
    unsigned char Handler;
    unsigned char StorageLabel;
    const char code *Key;
    const unsigned char code *DefaultValue;
    const unsigned char code *MinValue;
    const unsigned char code *MaxValue;
} ParameterDef;

void Parameters_Init(void);
void Parameters_Read(unsigned char index, unsigned char *destination);
void Parameters_Commit(unsigned char index, unsigned char *source);
void Parameters_ResetBusiness(void);
void Parameters_ApplyAllLocal(void);
unsigned char Parameters_GetType(unsigned char index);

#endif
