/*------------------------------------------------------------------------------
  Copyright 2019 Kengwayd.Dong

  Last Updated    : 2019/05/19
------------------------------------------------------------------------------*/

#include "drvi2c_aml.h"

sony_result_t drvi2c_aml_Read(sony_i2c_t* pI2c, uint8_t deviceAddress, uint8_t* pData,
                  uint32_t size, uint8_t mode)
{
    struct i2c_adapter *i2c_adap = NULL;
    struct i2c_msg msg;
    int nRetCode;

    SONY_TRACE_I2C_ENTER("drvi2c_aml_Read");
    deviceAddress>>=1;

    SONY_ARG_UNUSED(mode);

    if(!pI2c) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    i2c_adap = (struct i2c_adapter *)(pI2c->user);
    if(!i2c_adap) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    memset(&msg, 0, sizeof(msg));
    msg.addr = deviceAddress;
    msg.flags |=  I2C_M_RD;
    msg.buf = pData;
    msg.len = size;
    nRetCode = i2c_transfer(i2c_adap, &msg, 1);
    if(nRetCode != 1) {
        printk("drvi2c_aml_Read %#x,nRetCode=%d\n",deviceAddress,nRetCode);
        SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_I2C);
    }
    SONY_TRACE_I2C_RETURN(SONY_RESULT_OK);
}

sony_result_t drvi2c_aml_Write(sony_i2c_t* pI2c, uint8_t deviceAddress, const uint8_t * pData,
                  uint32_t size, uint8_t mode)
{
    struct i2c_adapter *i2c_adap = NULL;
    struct i2c_msg msg;
    int nRetCode;

    SONY_TRACE_I2C_ENTER("drvi2c_aml_Write");
    deviceAddress>>=1;

    SONY_ARG_UNUSED(mode);

    if(!pI2c) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    i2c_adap = (struct i2c_adapter *)(pI2c->user);
    if(!i2c_adap) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    memset(&msg, 0, sizeof(msg));
    msg.addr = deviceAddress;
    msg.flags =  0;
    msg.buf = (char*)pData;
    msg.len = size;
    nRetCode = i2c_transfer(i2c_adap, &msg, 1);
    if(nRetCode != 1) {
        printk("drvi2c_aml_Write %#x,nRetCode=%d\n",deviceAddress,nRetCode);
        SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_I2C);
    }
    SONY_TRACE_I2C_RETURN(SONY_RESULT_OK);
}

sony_result_t drvi2c_aml_ReadRegister(sony_i2c_t* pI2c, uint8_t deviceAddress, uint8_t subAddress,
                  uint8_t* pData, uint32_t size)
{
    struct i2c_adapter *i2c_adap = NULL;
    struct i2c_msg msg[2];
    int nRetCode;

    SONY_TRACE_I2C_ENTER("drvi2c_aml_ReadRegister");
    deviceAddress>>=1;

    if(!pI2c) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    i2c_adap = (struct i2c_adapter *)(pI2c->user);
    if(!i2c_adap) SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);

    memset(&msg, 0, sizeof(msg));
    msg[0].addr = deviceAddress;
    msg[0].flags =  0;
    msg[0].buf = &subAddress;
    msg[0].len = 1;

    msg[1].addr = deviceAddress;
    msg[1].flags |=  I2C_M_RD;
    msg[1].buf = pData;
    msg[1].len = size;
    nRetCode = i2c_transfer(i2c_adap, msg, 2);
    if(nRetCode != 2) {
        printk("drvi2c_aml_ReadRegister nRetCode=%d\n",nRetCode);
        SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_I2C);
    }
    SONY_TRACE_I2C_RETURN(SONY_RESULT_OK);
}

/* I2c object creation */
sony_result_t drvi2c_aml_CreateI2c(sony_i2c_t* pI2c, struct i2c_adapter *i2c_adap)
{
    SONY_TRACE_I2C_ENTER("drvi2c_aml_CreateI2c");

    if((!pI2c) || (!i2c_adap)){
        SONY_TRACE_I2C_RETURN(SONY_RESULT_ERROR_ARG);
    }

    pI2c->Read = drvi2c_aml_Read;
    pI2c->Write = drvi2c_aml_Write;
    pI2c->ReadRegister = drvi2c_aml_ReadRegister;
    pI2c->WriteRegister = sony_i2c_CommonWriteRegister;
    pI2c->WriteOneRegister = sony_i2c_CommonWriteOneRegister;
    pI2c->gwAddress = 0;
    pI2c->gwSub = 0;
    pI2c->user = i2c_adap; /* Store driver object to user pointer */

    SONY_TRACE_I2C_RETURN(SONY_RESULT_OK);
}



