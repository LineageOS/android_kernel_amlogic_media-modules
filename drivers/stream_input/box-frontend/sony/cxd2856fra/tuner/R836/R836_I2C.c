#include "R836_I2C.h"
#include "sony_tuner_r836.h"

bool R836_I2C_Write_Len(R836_I2C_LEN_TYPE *I2C_Info)
{
	sony_result_t r;
	uint8_t buffer[64] = {0};
	int i = 0;
	int size = 0;

	buffer[0] = I2C_Info->RegAddr;
	for(i = 0;i < I2C_Info->Len; i++){
		buffer[1+i] = I2C_Info->Data[i];
	}

	size = I2C_Info->Len+1;

    if (g_pR836Tuner->flags==1) {
        g_pR836Tuner->i2cAddress = I2C_Info->I2cAddr;
    }

	r = g_pR836Tuner->pI2c->Write(g_pR836Tuner->pI2c, g_pR836Tuner->i2cAddress,buffer,size,0);
	if( r != SONY_RESULT_OK){
		return false;
	}

	return true;
}

bool R836_I2C_Read_Len(R836_I2C_LEN_TYPE *I2C_Info)
{
	sony_result_t r;
	uint8_t buffer[64] = {0};
	int i = 0;
	int size = 0;

	size = I2C_Info->Len;
    if (g_pR836Tuner->flags==1) {
        g_pR836Tuner->i2cAddress = I2C_Info->I2cAddr;
    }
	r = g_pR836Tuner->pI2c->Read(g_pR836Tuner->pI2c, g_pR836Tuner->i2cAddress,buffer,size,0);
	if( r != SONY_RESULT_OK){
		return false;
	}

	for(i = 0;i < size;i++){
		I2C_Info->Data[i] = R836_Convert(buffer[i]);
	}

	return true;
}

bool R836_I2C_Write(R836_I2C_TYPE *I2C_Info)
{
	//AVL_uint32 r = 0;
	R836_I2C_LEN_TYPE i2c_para;

	i2c_para.RegAddr = I2C_Info->RegAddr;
	i2c_para.Data[0] = I2C_Info->Data;
	i2c_para.Len = 1;
    i2c_para.I2cAddr = I2C_Info->I2cAddr;

	if (R836_I2C_Write_Len(&i2c_para) != true)
	{
		return false;
	}

	return true;
}

int R836_Convert(int InvertNum)
{
	int ReturnNum = 0;
	int AddNum    = 0x80;
	int BitNum    = 0x01;
	int CuntNum   = 0;

	for(CuntNum = 0;CuntNum < 8;CuntNum ++)
	{
		if(BitNum & InvertNum)
			ReturnNum += AddNum;

		AddNum /= 2;
		BitNum *= 2;
	}

	return ReturnNum;
}