/*
 *           Copyright 2007-2014 Availink, Inc.
 *
 *  This software contains Availink proprietary information and
 *  its use and disclosure are restricted solely to the terms in
 *  the corresponding written license agreement. It shall not be 
 *  disclosed to anyone other than valid licensees without
 *  written permission of Availink, Inc.
 *
 */

#include <linux/delay.h>
#include <linux/i2c.h>
#include "user_defined_function.h"


AVL_uint32 AVL_IBSP_Reset(void)
{
    return(0);
}

AVL_uint32 AVL_IBSP_Delay(AVL_uint32 uiDelay_ms)
{
    msleep(uiDelay_ms);
    return(0);
}

AVL_uint32 AVL_IBSP_I2C_Read(AVL_uint16 usSlaveAddr,  AVL_puchar pucBuff, AVL_puint16 pusSize)
{
    int nRetCode = 0;
    struct i2c_msg msg;

    AVLFE_CTRL_T *dev;

    if(!pucBuff || !pusSize){
        printk("AVL_IBSP_I2C_Read invalid parameters !!\n");
        return -1;
    }

    dev = avlfe_get_cur_dev(usSlaveAddr);
    if (!dev || !dev->i2c_adap)
        return -1;

    //read real pucBuff 
    memset(&msg, 0, sizeof(msg));
    msg.addr = usSlaveAddr & 0xFF;
    msg.flags |=  I2C_M_RD;  //write  I2C_M_RD=0x01
    msg.buf = pucBuff;
    msg.len = *pusSize;

    nRetCode = i2c_transfer(dev->i2c_adap, &msg, 1);

    if(nRetCode != 1) {
        printk("AVL_IBSP_I2C_Read nRetCode=%d\n",nRetCode);
        return -1;
    }
    return(0);
}

AVL_uint32 AVL_IBSP_I2C_Write(AVL_uint16 usSlaveAddr,  AVL_puchar pucBuff,  AVL_puint16  pusSize)
{
    int nRetCode = 0;
    struct i2c_msg msg;         /*construct 2 msgs, 1 for reg addr, 1 for reg value, send together*/
    AVLFE_CTRL_T *dev;

    if(!pucBuff || !pusSize){
        printk("AVL_IBSP_I2C_Read invalid parameters !!\n");
        return -1;
    }

    dev = avlfe_get_cur_dev(usSlaveAddr);
    if (!dev || !dev->i2c_adap)
        return -1;

    /*write value*/
    memset(&msg, 0, sizeof(msg));
    msg.addr = usSlaveAddr & 0xFF;
    msg.flags = 0;  //I2C_M_NOSTART;	/*i2c_transfer will emit a stop flag, so we should send 2 msg together,
                    // * and the second msg's flag=I2C_M_NOSTART, to get the right timing*/
    msg.buf = pucBuff;
    msg.len = *pusSize;

    nRetCode = i2c_transfer(dev->i2c_adap, &msg, 1);
    if(nRetCode != 1) {
        printk("AVL_IBSP_I2C_Write nRetCode=%d\n",nRetCode);
        return -1;
    }

    return 0;
}

AVL_uint32 AVL_IBSP_Initialize(void)
{
    return(0);
}

AVL_uint32 AVL_IBSP_InitSemaphore(AVL_psemaphore pSemaphore)
{
    sema_init(pSemaphore, 1);
    return(0);
}

AVL_uint32 AVL_IBSP_ReleaseSemaphore(AVL_psemaphore pSemaphore)
{
    up(pSemaphore);
    return 0;
}

AVL_uint32 AVL_IBSP_WaitSemaphore(AVL_psemaphore pSemaphore)
{
    return(down_interruptible(pSemaphore));
}

AVL_uint32 AVL_IBSP_Dispose(void)
{
    return(0);
}


