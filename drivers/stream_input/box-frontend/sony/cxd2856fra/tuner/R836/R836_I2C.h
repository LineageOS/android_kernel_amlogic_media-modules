#ifndef R836_I2C_H
#define R836_I2C_H

#include <linux/types.h>

#define R836_TRUE	0
#define R836_FALSE	1
#define BOOL	bool

//----------------------------------------------------------//
//                   Type Define                                    //
//----------------------------------------------------------//
typedef unsigned char UINT8;
typedef unsigned short UINT16;
typedef unsigned int UINT32;
//#define UINT8  unsigned char
//#define UINT16 unsigned short
//#define UINT32 unsigned long


typedef struct _R836_I2C_LEN_TYPE
{
	UINT8 Data[100];
	UINT8 RegAddr;
	UINT8 Len;
	UINT8 I2cAddr;
	UINT8 Temp;
}R836_I2C_LEN_TYPE;

typedef struct _R836_I2C_TYPE
{
	UINT8 RegAddr;
	UINT8 Data;
	UINT8 I2cAddr;
	UINT8 Temp;
}R836_I2C_TYPE;

bool R836_I2C_Write_Len(R836_I2C_LEN_TYPE *I2C_Info);
bool R836_I2C_Read_Len(R836_I2C_LEN_TYPE *I2C_Info);
bool R836_I2C_Write(R836_I2C_TYPE *I2C_Info);
int R836_Convert(int InvertNum);
#endif