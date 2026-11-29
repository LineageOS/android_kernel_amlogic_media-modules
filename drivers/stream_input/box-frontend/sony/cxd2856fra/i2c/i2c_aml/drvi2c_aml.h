/*------------------------------------------------------------------------------
  Copyright 2016 Sony Semiconductor Solutions Corporation

  Last Updated    : 2016/06/24
  Modification ID : 3b74e280b7ad8ce430b6a9419ac53e8f2e3737f9
------------------------------------------------------------------------------*/

#ifndef DRVI2C_AML_H
#define DRVI2C_AML_H

#include "sony_i2c.h"
#include <linux/i2c.h>

/* Bridge of I2C code */

sony_result_t drvi2c_aml_Read(sony_i2c_t* pI2c, uint8_t deviceAddress, uint8_t* pData,
                  uint32_t size, uint8_t mode);

sony_result_t drvi2c_aml_Write(sony_i2c_t* pI2c, uint8_t deviceAddress, const uint8_t * pData,
                  uint32_t size, uint8_t mode);

sony_result_t drvi2c_aml_ReadRegister(sony_i2c_t* pI2c, uint8_t deviceAddress, uint8_t subAddress,
                  uint8_t* pData, uint32_t size);

sony_result_t drvi2c_aml_CreateI2c(sony_i2c_t* pI2c,struct i2c_adapter *i2c_adap);

#endif /* DRVI2C_AML_H */
