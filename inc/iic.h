#ifndef __IIC_H__
#define __IIC_H__


void I2C_Init(void);

void I2C_Start(void);

void I2C_Stop(void);

void I2C_WriteByte(unsigned char byte);

void I2C_SendArray(unsigned char* arr, unsigned char len);


#endif
