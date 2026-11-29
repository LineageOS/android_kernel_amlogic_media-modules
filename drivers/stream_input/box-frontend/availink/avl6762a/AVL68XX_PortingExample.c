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
//#define FAST_LOCK

#include "src/AVL_Demod.h"
#include "AVL_Tuner.h"
#include "R836/R836_API.h"

//AVL_uint32 g_ChipNo = 0;//support two demod chips

#if 0
#if defined(CONFIG_AM_AVL6812_MODULE) || defined(CONFIG_AM_AVL6812)
AVL_DemodMode eStartupMode = AVL_DVBC;
#else
AVL_DemodMode eStartupMode = AVL_DVBTX;
#endif
#endif
MODULE_PARM_DESC(signalCNT, "signal check counter");
static int signalCNT = 60;
module_param(signalCNT, int, 0644);


typedef struct s_DVBTx_Channel_TS
{
    // number, example 474*1000 is RF frequency 474MHz.
    int channel_freq_khz;
    // number, example 8000 is 8MHz bandwith channel.
    int channel_bandwith_khz;

    AVL_DVBTx_Standard channel_type;
    // 0 - Low priority layer, 1 - High priority layer
    unsigned char dvbt_hierarchy_layer;
    // data PLP id, 0 to 255; for single PLP DVBT2 channel, this ID is 0; for DVBT channel, this ID isn't used.
    unsigned char data_plp_id;
    AVL_DVBT2_PROFILE channel_profile;
}s_DVBTx_Channel_TS;

static AVL_DVBTxBandWidth m_nBand[2] = {AVL_DVBTx_BW_8M,AVL_DVBTx_BW_8M};
static int m_nCurPLP_ID[2];
//int current_table_index = 0;
#define MAX_CHANNEL_INFO 256
static s_DVBTx_Channel_TS global_channel_ts_table[2][MAX_CHANNEL_INFO];
static AVL_uint16 g_nChannel_ts_total[2] = {0,0};

#define R836_I2C_ADDR  (0x34>>1)

static AVL_Tuner global_tuner_t_c[2] = {
{
    0x60,
    AVL_STATUS_UNLOCK,//tuner lock status

    DTVMode_DVBTX,
    666*1000*1000,
    36*1000*1000,
    8000*1000,
    340*1000*1000,               //LPF setting, not used for T/C tuner

    NULL,
      
},
{
    0x60,
    AVL_STATUS_UNLOCK,//tuner lock status

    DTVMode_DVBTX,
    666*1000*1000,
    36*1000*1000,
    8000*1000,
    340*1000*1000,               //LPF setting, not used for T/C tuner

    NULL,
      
}
};


#define Sub_abs(a,b) ((a>=b)?(a-b):(b-a))
#define AVL_min(x,y) (((x) < (y)) ? (x) : (y))
#define EAST 0
#define WEST 1

static int AVL_CheckPLP(int uiChipNo,int bLockPLP,int bCheckDVBT);

#if 1//def TEST_DRIVER
int AVL_Check_LockStatus(int uiChipNo,AVL_uchar *pLockFlag)
{
    AVL_uint16  times_out_cnt = 0;
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_uchar   ucLockStatus = 0;
    AVL_uchar   ucSigExist = 1;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_DemodMode eCurrentDemodMode;
    int rc=-1;

    *pLockFlag = 0;
    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    // check the lock status of the demod
    while(times_out_cnt<signalCNT)//this time-out window can be customized
    {

        AVL_IBSP_Delay(15);
        // No signal Detection
        if(eCurrentDemodMode ==  AVL_DVBTX)
        {         
          if(times_out_cnt==0)
          {
              AVL_IBSP_Delay(150);//delay for AGC setting to give a reliable signal detection result
          }
          AVL_Demod_DVBTxSignalDetection(&ucSigExist, uiChipNo);
          if(ucSigExist==0)//ucSigExist=0:nosignal 1:have signal 2:unknow
          {
             PRINTF("[AVL_Check_LockStatus] ---- NoSignal Channel! times_out_cnt=%d---- \n",times_out_cnt);
             break;
          }
        }       
        r = AVL_Demod_GetLockStatus(&ucLockStatus, uiChipNo);
        if(r != AVL_EC_OK)
        {
            PRINTF("[AVL_Check_LockStatus] AVL_GetLockStatus Failed!\n");
            return rc;
        }
        if(ucLockStatus == 1)
        {
            PRINTF("[AVL_Check_LockStatus] --- Channel locked! ---\n");
            if (eCurrentDemodMode==AVL_DVBTX) {
                rc=AVL_CheckPLP(uiChipNo,0,1);
            }
            *pLockFlag = 1;
            return rc;
        }
        times_out_cnt++;
    }
    PRINTF("[AVL_Check_LockStatus] channel unlocked!\n");
    return rc;
}
#endif

static int AVL_CheckPLP(int uiChipNo,int bLockPLP,int bCheckDVBT)
{
	int return_code = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_DVBTxScanInfo stDVBTxScanInfo;
    AVL_uchar     ucDataPLPArray[256];
    AVL_uchar ucDataPLPNumber;
    int i;
    int plp_id=0xFFFF;

    if (g_nChannel_ts_total[uiChipNo] == 0) {
        return_code = AVL_Demod_DVBTxGetScanInfo(&stDVBTxScanInfo, uiChipNo); 
        if (return_code!=0) {
            return -1;
        }
        if (stDVBTxScanInfo.eTxStandard == AVL_DVBTx_Standard_T2) { //get PLP ID list only for DVBT2 signal, not for DVBT
            return_code = AVL_Demod_DVBT2GetPLPList(ucDataPLPArray, &ucDataPLPNumber, uiChipNo);
            if (return_code!=0) {
                return -1;
            }
            for (i = 0; i < ucDataPLPNumber; i++) {
                PRINTF("[DVB-T2_Scan_Info] DATA PLP ID is %d, profile = %d\n", ucDataPLPArray[i], stDVBTxScanInfo.ucTxInfo);

                // save data plp id
                global_channel_ts_table[uiChipNo][i].data_plp_id = ucDataPLPArray[i];
                // 0 - DVBT; 1 - DVBT2.
                global_channel_ts_table[uiChipNo][i].channel_type = AVL_DVBTx_Standard_T2;
                // 0 - Base profile; 1 - Lite profile.
                global_channel_ts_table[uiChipNo][i].channel_profile = (AVL_DVBT2_PROFILE)stDVBTxScanInfo.ucTxInfo;
            }
            g_nChannel_ts_total[uiChipNo] = i;
            if (i && bLockPLP) {
                int profile=AVL_DVBT2_PROFILE_UNKNOWN;
                for (i=0;i<g_nChannel_ts_total[uiChipNo];++i) {
                    if (m_nCurPLP_ID[uiChipNo]==global_channel_ts_table[uiChipNo][i].data_plp_id) {
                        plp_id=m_nCurPLP_ID[uiChipNo];
                        profile=global_channel_ts_table[uiChipNo][i].channel_profile;
                        break;
                    }
                }

                do {
                    if (plp_id == 0xFFFF) {
                        m_nCurPLP_ID[uiChipNo]=plp_id=global_channel_ts_table[uiChipNo][0].data_plp_id;
                        if (m_nCurPLP_ID[uiChipNo]==0) {
                            break;
                        }
                    }

                    AVL_Demod_DVBT2AutoLock(m_nBand[uiChipNo], profile, plp_id, uiChipNo);
                } while (0);
            }
        } else if(bCheckDVBT && (stDVBTxScanInfo.eTxStandard == AVL_DVBTx_Standard_T)){
            global_channel_ts_table[uiChipNo][0].channel_type = AVL_DVBTx_Standard_T;
            g_nChannel_ts_total[uiChipNo] = 1;
        } else{
            return -1;
        }
    }
    return global_channel_ts_table[uiChipNo][0].channel_type;
}

void AVL_Check_LockStatusNodelay(int uiChipNo,AVL_uchar *pLockFlag,AVL_DemodMode eStartupMode)
{
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_uchar   ucLockStatus = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_uchar ucSignalExist = 0;

    *pLockFlag = 0;

    if (eStartupMode!=AVL_DVBC) {
        switch (eStartupMode) {
        case AVL_DVBC:
            r=AVL_Demod_DVBCSignalDetection(&ucSignalExist, uiChipNo); 
            break;

        case AVL_ISDBT:
            r=ISDBT_GetSignalDetection(&ucSignalExist, uiChipNo); 
            break;

        case AVL_DVBTX:
            r=AVL_Demod_DVBTxSignalDetection(&ucSignalExist, uiChipNo); 
            break;

        default:
            break;
        }
        if (!ucSignalExist) {
            return;
        }
        if(r != AVL_EC_OK)
        {
            PRINTF("[AVL_Check_LockStatus] Signal Detect Failed!\n");
            return;
        }
    }

    r = AVL_Demod_GetLockStatus(&ucLockStatus, uiChipNo);
    if(r != AVL_EC_OK)
    {
        PRINTF("[AVL_Check_LockStatus] AVL_GetLockStatus Failed!\n");
        return;
    }

    *pLockFlag = ucLockStatus;
    if (ucLockStatus) {
        if (eStartupMode==AVL_DVBTX) {
            AVL_CheckPLP(uiChipNo,0,1);
        }
    } else{
        *pLockFlag = 2;
        if (eStartupMode==AVL_DVBTX) {
            AVL_CheckPLP(uiChipNo,1,0);
        }
    }
}

static AVL_ErrorCode DVB_Tx_tuner_Lock(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    AVL_Tuner     *pTuner       = &global_tuner_t_c[uiChipNo];
#ifndef FAST_LOCK
    AVL_uchar     tuner_lock_retry = 0;
#endif
    //AVL_uint32 uiChipNo = g_ChipNo;
    
    pTuner->uiRFFrequencyHz  = Freq_Khz*1000;
    pTuner->uiBandwidthHz = BandWidth_Khz*1000;
    pTuner->eDTVMode = DTVMode_DVBTX;
    
    
    if(pTuner->fpLockFunc != NULL)
    {
        // Open the I2C bus for Tx/C tuner
        AVL_Demod_I2CBypassOn(uiChipNo);
        return_code = pTuner->fpLockFunc(pTuner);
        AVL_Demod_I2CBypassOff(uiChipNo);
        if(return_code != AVL_EC_OK)
        {
            PRINTF("[DVB_Tx_tuner_Lock] Tuner lock function Failed!\n");
            return (return_code);
        }
    }
    else
    {
        PRINTF("[DVB_Tx_tuner_Lock] Tuner lock function is NULL,............WARNING.!\n");
    }
#ifdef FAST_LOCK
    AVL_IBSP_Delay(50);
#else
    //check the tuner is locked
    if(pTuner->fpGetLockStatusFunc != NULL)
    {
        while(tuner_lock_retry <= 5)
        {
             AVL_IBSP_Delay(10);
            AVL_Demod_I2CBypassOn(uiChipNo);
            return_code = pTuner->fpGetLockStatusFunc(pTuner);
            AVL_Demod_I2CBypassOff(uiChipNo);
            if(return_code!=AVL_EC_OK)
            {
                PRINTF("[DVB_Tx_tuner_Lock] Tuner error or I2C error!\n");
                return return_code;
            }
    
            if(pTuner->ucTunerLocked == 1)
            {
                 PRINTF("[DVB_Tx_tuner_Lock] Tuner locked!\n");
                break;
            }
            else
            {
                tuner_lock_retry++;
                PRINTF("[DVB_Tx_tuner_Lock] Tuner unlock!\n");

            }
             //AVL_Demod_I2CBypassOff(uiChipNo);
        }
    }
    else
    {
        PRINTF("[DVB_Tx_tuner_Lock] Tuner check status function is NULL,............WARNING.!\n");
    }
#endif
    return(return_code);
}

static AVL_ErrorCode DVB_C_tuner_Lock(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint32 BandWidth_Khz,int bJ83B)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    AVL_Tuner *pTuner = &global_tuner_t_c[uiChipNo];
    AVL_uchar tuner_lock_retry = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;

    pTuner->uiRFFrequencyHz= Freq_Khz*1000;
    pTuner->uiBandwidthHz = BandWidth_Khz*1150;///should be set different, the rolloff  is 0.15.
    pTuner->eDTVMode = DTVMode_DVBC;
    pTuner->bJ83B = bJ83B;
    
     if(pTuner->fpLockFunc != NULL)
     {
         AVL_Demod_I2CBypassOn(uiChipNo);
         return_code = pTuner->fpLockFunc(pTuner);
         AVL_Demod_I2CBypassOff(uiChipNo);
         if(return_code!=AVL_EC_OK)
         {
             PRINTF("[DVB_C_tuner_Lock] Tuner lock function Failed!\n");
             return (return_code);
         }
     }
     else
     {
         PRINTF("[DVB_C_tuner_Lock] Tuner lock function is NULL,............WARRING.!\n");
     }
     
     //check the tuner is locked
     if(pTuner->fpGetLockStatusFunc != NULL)
     {
         while(tuner_lock_retry <= 5)
         {
             AVL_IBSP_Delay(10);
             AVL_Demod_I2CBypassOn(uiChipNo);
             return_code = pTuner->fpGetLockStatusFunc(pTuner);
             AVL_Demod_I2CBypassOff(uiChipNo);
             if(return_code!=AVL_EC_OK)
             {
                 PRINTF("[DVB_C_tuner_Lock] Tuner error or I2C error!\n");
                 return return_code;
             }
    
             if(pTuner->ucTunerLocked == 1)
             {
                 break;
             }
             else
             {
                 tuner_lock_retry++;
                 PRINTF("[DVB_C_tuner_Lock] Tuner unlock!\n");
             }
         }
     }
     else
     {
         PRINTF("[DVB_C_tuner_Lock] Tuner check status function is NULL,............WARRING.!\n");
     }
     return return_code;
}

static AVL_ErrorCode ISDBT_tuner_Lock(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    AVL_Tuner *pTuner = &global_tuner_t_c[uiChipNo];
    AVL_uchar tuner_lock_retry = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;
    
    pTuner->uiRFFrequencyHz = Freq_Khz*1000;
    pTuner->uiBandwidthHz = BandWidth_Khz*1000;
    pTuner->eDTVMode = DTVMode_ISDBT;
    
    if(pTuner->fpLockFunc != NULL)
    {
        AVL_Demod_I2CBypassOn(uiChipNo);
        return_code = pTuner->fpLockFunc(pTuner);
        AVL_Demod_I2CBypassOff(uiChipNo);
        if(return_code != AVL_EC_OK)
        {
            PRINTF("[ISDBT_tuner_Lock] Tuner lock function Failed!\n");
            return (return_code);
        }
    }
    else
    {
        PRINTF("[ISDBT_tuner_Lock] Tuner lock function is NULL,............WARNING.!\n");
    }
    
    //check the tuner is locked
    if(pTuner->fpGetLockStatusFunc != NULL)
    {
        while(tuner_lock_retry <= 5)
        {
            AVL_IBSP_Delay(10);
            AVL_Demod_I2CBypassOn(uiChipNo);
            return_code = pTuner->fpGetLockStatusFunc(pTuner);
            AVL_Demod_I2CBypassOff(uiChipNo);
            if(return_code!=AVL_EC_OK)
            {
                PRINTF("[ISDBT_tuner_Lock] Tuner error or I2C error!\n");
                return return_code;
            }
    
            if(pTuner->ucTunerLocked == 1)
            {
                 PRINTF("[ISDBT_tuner_Lock] Tuner locked!\n");
                break;
            }
            else
            {
                tuner_lock_retry++;
                PRINTF("[ISDBT_tuner_Lock] Tuner unlock!\n");
            }
        }
    }
    else
    {
        PRINTF("[ISDBT_tuner_Lock] Tuner check status function is NULL,............WARNING.!\n");
    }
    return(return_code);
}

static AVL_ErrorCode AVL_Init(void *pDev,AVL_DemodMode eStartupMode,int uiChipNo)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    //static AVL_uchar tuner_t2_isdbt_c_initflag = 0;
    AVL_uchar tuner_t2_isdbt_c_initflag = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_uint32 uiChipID = 0;
    AVL_uint32 uiFamilyID ;
    AVLFE_CTRL_T *dev;

    dev=(AVLFE_CTRL_T *)pDev;
    gstChipInternalArray[uiChipNo].pDev=pDev;
    if (uiChipNo==0) {
        if (dev->i2c_addr==0x14 || dev->i2c_addr==0x15) {
            AVL_CommonConfigChip0.usI2CAddr=dev->i2c_addr;
        }
        gstChipInternalArray[uiChipNo].usI2CAddr = AVL_CommonConfigChip0.usI2CAddr;
    } else {
        if (dev->i2c_addr==0x14 || dev->i2c_addr==0x15) {
            AVL_CommonConfigChip1.usI2CAddr=dev->i2c_addr;
        }
        gstChipInternalArray[uiChipNo].usI2CAddr = AVL_CommonConfigChip1.usI2CAddr;
    }
    
    global_tuner_t_c[uiChipNo].usTunerI2CAddr         = R836_I2C_ADDR;
    global_tuner_t_c[uiChipNo].fpInitializeFunc       =R836_Initialize;
    global_tuner_t_c[uiChipNo].fpLockFunc             =R836_Lock;
    global_tuner_t_c[uiChipNo].fpGetLockStatusFunc    =R836_GetLockStatus;
    global_tuner_t_c[uiChipNo].fpGetRFStrength        =R836_GetRFStrength;
    global_tuner_t_c[uiChipNo].fpSetPowerMode         =R836_SetPowerMode;
    global_tuner_t_c[uiChipNo].fpSetLoopthrough       =R836_SetLoopthrough;
    global_tuner_t_c[uiChipNo].usTunerI2CAddr         |= uiChipNo<<8;
    global_tuner_t_c[uiChipNo].id         = uiChipNo;

    return_code = AVL_Demod_GetChipID(&uiChipID,uiChipNo);
    if(return_code == AVL_EC_OK){
        if(uiChipID == 0xb) uiChipID = 6882;
        else if(uiChipID == 0xf) uiChipID = 6862;
        else if(uiChipID == 0xd) uiChipID = 6812;
        else if(uiChipID == 0xe) uiChipID = 6762;
        PRINTF("[GetChipId] chip id:AVL%d\n",uiChipID);
    } else {
        PRINTF("[GetChipId] get chip id Fail.\n");
        return return_code;
    }
    
    return_code = GetFamilyID_Demod(&uiFamilyID, uiChipNo);
    if(return_code == AVL_EC_OK)
        PRINTF("[GetChipId] Family ID:0x%x\n",uiFamilyID);
    else
        PRINTF("[GetChipId] get Family ID Fail.\n");

    return_code=AVL_Demod_Initialize(eStartupMode, uiChipNo);
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_Init] AVL_Initialize Failed!\n");
        return return_code;
    }
    else
    {
        PRINTF("[AVL_Init] AVL_Initialize Booted!\n");
    }

    //if T/C tuner isn't initialized
    if(tuner_t2_isdbt_c_initflag == 0)
    {
        tuner_t2_isdbt_c_initflag = 1;

        // Open the I2C bus for tuner
        
        if(global_tuner_t_c[uiChipNo].fpInitializeFunc != NULL)
        {
            AVL_Demod_I2CBypassOn(uiChipNo);
            return_code = global_tuner_t_c[uiChipNo].fpInitializeFunc(&global_tuner_t_c[uiChipNo]);
            AVL_Demod_I2CBypassOff(uiChipNo);
            if(return_code!=AVL_EC_OK)
            {
                PRINTF("[AVL_Init] T/C Tuner Init Failed!\n");
            }           
        }

        // Close the I2C bus to avoid interference
    }

    PRINTF("[AVL_Init] ok\n");

    return return_code;
}

static AVL_DVBTxBandWidth Convert2DemodBand(AVL_uint16 BandWidth_Khz)
{
    AVL_DVBTxBandWidth nBand = AVL_DVBTx_BW_8M;

    if(BandWidth_Khz == 1700)
     {
         nBand = AVL_DVBTx_BW_1M7;
     }
     else if(BandWidth_Khz == 5000)
     {
         nBand = AVL_DVBTx_BW_5M;
     }
     else if(BandWidth_Khz == 6000)
     {
         nBand = AVL_DVBTx_BW_6M;
     }
     else if(BandWidth_Khz == 7000)
     {
         nBand = AVL_DVBTx_BW_7M;
     }
     else if(BandWidth_Khz == 8000)
     {
         nBand = AVL_DVBTx_BW_8M;
     }
     else
     {
         PRINTF("[Convert2DemodBand] BandWidth_Khz is Err\n");
         nBand = AVL_DVBTx_BW_8M;
     }
     return nBand;
}

AVL_ErrorCode AVL_LockChannel_T(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz, AVL_int32 DVBT_layer_info)
{
    AVL_ErrorCode        return_code = AVL_EC_OK;
    //AVL_uint32 uiChipNo = g_ChipNo;
#if 0
    AVL_DemodMode eCurrentDemodMode;
    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    if(eCurrentDemodMode !=  AVL_DVBTX)
    {
        PRINTF("[AVL_LockChannel_T] demod mode is not DVB-Tx,Err.\n");
        return AVL_EC_GENERAL_FAIL;
    }
#endif

    return_code = AVL_Demod_DVBTxHalt(uiChipNo);
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_T] Failed call AVL_Demod_DVBTxHalt!\n");
    }

    g_nChannel_ts_total[uiChipNo]=0;
    m_nCurPLP_ID[uiChipNo]=0xFFFF;

    return_code = DVB_Tx_tuner_Lock(uiChipNo,Freq_Khz,BandWidth_Khz);
    
    PRINTF("[AVL_LockChannel_T] Freq is %d MHz, Bandwide is %d MHz, Layer Info is %d (0 : LP; 1 : HP)\n",
                       Freq_Khz/1000, BandWidth_Khz/1000, DVBT_layer_info);

    m_nBand[uiChipNo] = Convert2DemodBand(BandWidth_Khz);

    return_code = AVL_Demod_DVBTAutoLock(m_nBand[uiChipNo], DVBT_layer_info, uiChipNo);
    
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_T] Failed to lock the channel!\n");
    }

    return return_code;
}

AVL_ErrorCode AVL_LockChannel_T2(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz, AVL_uchar T2_Profile, AVL_int32 PLP_ID)
{
    
    AVL_ErrorCode        return_code = AVL_EC_OK;
    //AVL_uint32 uiChipNo = g_ChipNo;
#if 0
    AVL_DemodMode eCurrentDemodMode;

    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    if(eCurrentDemodMode !=  AVL_DVBTX)
    {
        PRINTF("[AVL_LockChannel_T2] demod mode is not DVB-Tx,Err.\n");
        return AVL_EC_GENERAL_FAIL;
    }
#endif

    PRINTF("[AVL_LockChannel_T2] Freq is %d MHz, Bandwide is %d MHz, DATA PLP ID is %d \n",
                       Freq_Khz/1000, BandWidth_Khz/1000, PLP_ID);

    if (PLP_ID >= 255) {
        PLP_ID=0;
    }

    return_code = AVL_Demod_DVBTxHalt(uiChipNo);
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_T2] Failed call AVL_Demod_DVBTxHalt!\n");
    }

    g_nChannel_ts_total[uiChipNo]=0;
    m_nCurPLP_ID[uiChipNo]=PLP_ID;
    return_code = DVB_Tx_tuner_Lock(uiChipNo,Freq_Khz,BandWidth_Khz);
    m_nBand[uiChipNo] = Convert2DemodBand(BandWidth_Khz);

    return_code = AVL_Demod_DVBT2AutoLock(m_nBand[uiChipNo], (AVL_DVBT2_PROFILE)T2_Profile, PLP_ID, uiChipNo); 
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_T2] Failed to lock the channel!\n");
    }
    return return_code;
}

AVL_ErrorCode AVL_LockChannel_DVBC(int uiChipNo,AVL_uint32 Freq_Khz,AVL_int32 symbol_rate,int bJ83B,enum fe_modulation modulation)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_DemodMode eCurrentDemodMode;

    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    if(eCurrentDemodMode !=  AVL_DVBC)
    {
        PRINTF("[AVL_LockChannel_C] demod mode is not DVB-C,Err.\n");
        return AVL_EC_GENERAL_FAIL;
    }

    DVB_C_tuner_Lock(uiChipNo,Freq_Khz, symbol_rate,bJ83B);

    switch (modulation) {
    case QAM_16:
    case QAM_32:
    case QAM_64:
    case QAM_128:
    case QAM_256:
        return_code = AVL_Demod_DVBCManualLock(symbol_rate,modulation-1,uiChipNo);
        break;

    default:
        DVBC_SetSymbolRate_Demod(symbol_rate, uiChipNo);
        return_code = AVL_Demod_DVBCAutoLock(uiChipNo);
        break;
    }
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_C] Failed to lock the channel!\n");
        return return_code;
    }

    return return_code; 
}

AVL_ErrorCode AVL_LockChannel_ISDBT(int uiChipNo,AVL_uint32 Freq_Khz, AVL_uint16 BandWidth_Khz)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    AVL_DemodMode eCurrentDemodMode;
    //AVL_uint32 uiChipNo = g_ChipNo;

    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    if(eCurrentDemodMode != AVL_ISDBT)
    {
        PRINTF("[AVL_LockChannel_ISDBT] demod mode is not ISDBT,Err.\n");
        return AVL_EC_GENERAL_FAIL;
    }

    PRINTF("[AVL_LockChannel_ISDBT] Freq:%d Mhz,BandWidth_Khz:%d Khz\n",Freq_Khz/1000,BandWidth_Khz);
    
    ISDBT_tuner_Lock(uiChipNo,Freq_Khz, BandWidth_Khz);
    
    return_code = AVL_Demod_ISDBTAutoLock(uiChipNo, BandWidth_Khz == 8000 ? AVL_ISDBT_BW_8M : AVL_ISDBT_BW_6M);
    if(return_code != AVL_EC_OK)
    {
        PRINTF("[AVL_LockChannel_ISDBT] Failed to lock the channel!\n");
        return return_code;
    }

    return return_code; 
}


static AVL_ErrorCode AVL_SetWorkMode(int uiChipNo,AVL_DemodMode eDemodWorkMode)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    //AVL_uint32 uiChipNo= g_ChipNo;

    return_code = AVL_Demod_SetMode(eDemodWorkMode, uiChipNo);

     if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to set work mode!\n");
        return (return_code);
    }
       
    return (return_code);
}

#ifdef TEST_DRIVER
static AVL_ErrorCode AVL_ScanChannel_Tx(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz)
{
    AVL_ErrorCode return_code = AVL_EC_OK;
    //AVL_uint32 uiChipNo = g_ChipNo;
    AVL_DVBTxScanInfo stDVBTxScanInfo;
    AVL_DVBTxBandWidth nBand = AVL_DVBTx_BW_8M;
    AVL_DemodMode eCurrentDemodMode;

    AVL_uint16 cur_index = 0;
    AVL_uchar     ucLockFlag = 0;
    AVL_DVBT2_PROFILE     ucT2Profile = AVL_DVBT2_PROFILE_UNKNOWN;
    AVL_uchar     ucTemp = 0;
    AVL_uchar     ucDataPLPArray[255] = {0};
    AVL_uchar ucDataPLPNumber = 0;

    GetMode_Demod(&eCurrentDemodMode,uiChipNo);
    if(eCurrentDemodMode !=  AVL_DVBTX)
    {
        PRINTF("[AVL_LockChannel_T] demod mode is not DVB-Tx,Err.\n");
        return AVL_EC_GENERAL_FAIL;     
    }
    //=====Tuner Lock=====//
    PRINTF("[AVL_ChannelScan_Tx] Lock Tuner : \n===  Freq is %d MHz \n===  Bandwide is %d MHz \n",
                       Freq_Khz/1000, BandWidth_Khz/1000);
    return_code = DVB_Tx_tuner_Lock(uiChipNo,Freq_Khz,BandWidth_Khz);


    nBand = Convert2DemodBand(BandWidth_Khz);
    
    //=====Demod Lock=====//
    return_code = AVL_Demod_DVBTxChannelScan(nBand, AVL_DVBTx_LockMode_ALL, uiChipNo);
    PRINTF("[AVL_ChannelScan_Tx] Freq is %d MHz, Bandwide is %d MHz \n",
                       Freq_Khz/1000, BandWidth_Khz/1000);
    //=====Check Lock Status =====//   
    AVL_Check_LockStatus(&ucLockFlag);

    if(ucLockFlag == 1)//DVBTx is locked
    {
        PRINTF("[AVL_ChannelScan_Tx] Freq is %d MHz, Bandwide is %d MHz \n",
                       Freq_Khz/1000, BandWidth_Khz/1000);
        return_code |= AVL_Demod_DVBTxGetScanInfo(&stDVBTxScanInfo, uiChipNo);
    
        if(stDVBTxScanInfo.eTxStandard == AVL_DVBTx_Standard_T2)//get PLP ID list only for DVBT2 signal, not for DVBT
        {
            cur_index = g_nChannel_ts_total[uiChipNo];
            return_code = AVL_Demod_DVBT2GetPLPList(ucDataPLPArray, &ucDataPLPNumber, uiChipNo);

            for (ucTemp = 0; ucTemp < ucDataPLPNumber; ucTemp++)
            {
                PRINTF("[DVB-T2_Scan_Info] DATA PLP ID is %d, profile = %d\n",ucDataPLPArray[ucTemp], stDVBTxScanInfo.ucTxInfo); 

                //save channel RF frequency
                global_channel_ts_table[uiChipNo][cur_index].channel_freq_khz = Freq_Khz;
                // save channel bandwidth
                global_channel_ts_table[uiChipNo][cur_index].channel_bandwith_khz = BandWidth_Khz;
                // save data plp id
                global_channel_ts_table[uiChipNo][cur_index].data_plp_id = ucDataPLPArray[ucTemp];
                // 0 - DVBT; 1 - DVBT2.
                global_channel_ts_table[uiChipNo][cur_index].channel_type = AVL_DVBTx_Standard_T2;
                // 0 - Base profile; 1 - Lite profile.
                global_channel_ts_table[uiChipNo][cur_index].channel_profile = (AVL_DVBT2_PROFILE)stDVBTxScanInfo.ucTxInfo;

                cur_index++;
            }
            g_nChannel_ts_total[uiChipNo] = cur_index%MAX_CHANNEL_INFO;
            
            
            if (stDVBTxScanInfo.ucFEFInfo == 1)
            {  
                ucT2Profile = (AVL_DVBT2_PROFILE) stDVBTxScanInfo.ucTxInfo;
                
                if (ucT2Profile == AVL_DVBT2_PROFILE_BASE)//profile is base
                {         
                    //If T2 base is locked, try to lock T2 lite 
                    AVL_Demod_DVBTxChannelScan(nBand, AVL_DVBTx_LockMode_T2LITE, uiChipNo);
                    ucT2Profile = AVL_DVBT2_PROFILE_LITE;
                }
                else
                {         
                    //If T2 lite is locked, try to lock T2 base 
                    AVL_Demod_DVBTxChannelScan(nBand, AVL_DVBTx_LockMode_T2BASE, uiChipNo);                    
                    ucT2Profile = AVL_DVBT2_PROFILE_BASE;
                }
                AVL_Check_LockStatus(uiChipNo,&ucLockFlag);
                if(ucLockFlag == 1)//DVBTx is locked
                { 
                    cur_index = g_nChannel_ts_total[uiChipNo];
                    ucDataPLPNumber = 0;
                    return_code = AVL_Demod_DVBT2GetPLPList(ucDataPLPArray, &ucDataPLPNumber, uiChipNo);

                    // data PLP ID and common PLP ID pairing
                    for (ucTemp = 0; ucTemp < ucDataPLPNumber; ucTemp++)
                    {
                        PRINTF("[DVB-T2_Scan_Info] DATA PLP ID is %d, profile = %d\n",ucDataPLPArray[ucTemp], ucT2Profile); 

                        //save channel RF frequency
                        global_channel_ts_table[uiChipNo][cur_index].channel_freq_khz = Freq_Khz;
                        // save channel bandwidth
                        global_channel_ts_table[uiChipNo][cur_index].channel_bandwith_khz = BandWidth_Khz;
                        // save data plp id
                        global_channel_ts_table[uiChipNo][cur_index].data_plp_id = ucDataPLPArray[ucTemp];
                        // 0 - DVBT; 1 - DVBT2.
                        global_channel_ts_table[uiChipNo][cur_index].channel_type = AVL_DVBTx_Standard_T2;
                        // 0 - Base profile; 1 - Lite profile.
                        global_channel_ts_table[uiChipNo][cur_index].channel_profile = ucT2Profile;

                        cur_index++;
                    }
                    g_nChannel_ts_total[uiChipNo] = cur_index%MAX_CHANNEL_INFO;
                }
            }
            else
            {
                PRINTF("No FEF \n");
            }
        }
        else // DVBT
        {
            cur_index = g_nChannel_ts_total[uiChipNo];
            // save channel RF frequency
            global_channel_ts_table[uiChipNo][cur_index].channel_freq_khz = Freq_Khz;
            // save channel bandwidth
            global_channel_ts_table[uiChipNo][cur_index].channel_bandwith_khz = BandWidth_Khz;
            // save data plp id(not used for DVBT, set to 0xff)
            global_channel_ts_table[uiChipNo][cur_index].data_plp_id = 0;
            // 0 - DVBT; 1 - DVBT2.
            global_channel_ts_table[uiChipNo][cur_index].channel_type = AVL_DVBTx_Standard_T;
            // 0 - Low priority layer, 1 - High priority layer
            global_channel_ts_table[uiChipNo][cur_index].dvbt_hierarchy_layer = 1; 
            cur_index++;

            if(stDVBTxScanInfo.ucTxInfo == 1)// for hierarchy
            {
                // save channel RF frequency
                global_channel_ts_table[uiChipNo][cur_index].channel_freq_khz = Freq_Khz;
                // save channel bandwidth
                global_channel_ts_table[uiChipNo][cur_index].channel_bandwith_khz = BandWidth_Khz;
                // save data plp id(not used for DVBT, set to 0xff)
                global_channel_ts_table[uiChipNo][cur_index].data_plp_id = 0;
                // 0 - DVBT; 1 - DVBT2.
                global_channel_ts_table[uiChipNo][cur_index].channel_type = AVL_DVBTx_Standard_T;
                // 0 - Low priority layer, 1 - High priority layer
                global_channel_ts_table[uiChipNo][cur_index].dvbt_hierarchy_layer = 0; 
                
                cur_index++;
            }
            g_nChannel_ts_total[uiChipNo] = cur_index%MAX_CHANNEL_INFO;
        }
        
    }
    else // return for unlock
    {
        PRINTF("[DVBTx_Channel_ScanLock_Example] DVBTx channel scan is fail,Err.\n");
    }
    return return_code; 
}
#endif

AVL_ErrorCode get_SSI_info(int uiChipNo,unsigned short *pStrength)
{
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_Tuner    *pTuner;
    AVL_uint16 signal_strength = 0;// range 0 - 65535
    AVL_uchar ucSSI = 0;// range 0 - 100    
    AVL_int32  iRFPower = -100;//dBm
    AVL_DemodMode current_mode;
    //AVL_uint32 uiChipNo = g_ChipNo;

    *pStrength=0;
    r = GetMode_Demod(&current_mode,uiChipNo);
    switch(current_mode)
    {
        case AVL_DVBTX:
            pTuner = &global_tuner_t_c[uiChipNo];
            if(pTuner->fpGetRFStrength != NULL)
            {
                AVL_Demod_I2CBypassOn(uiChipNo);//before tuner control, the tuner I2C control path should be enabled
                pTuner->fpGetRFStrength(pTuner,&iRFPower);
                AVL_Demod_I2CBypassOff(uiChipNo);//before the control is done, the tuner I2C control path should be disabled to avoid interference towards tuner
                AVL_Demod_DVBTxGetNorDigSSI(&ucSSI,iRFPower,uiChipNo);
                *pStrength=ucSSI;
            }
            else
            {
                PRINTF("Tuner doesn't support RF signal estimation with unit dBm. Please contact with Availink for precise signal strength indicator.");
            }

            //the range for returned signal_strength is 0 to 100
            //PRINTF("SSI is %d\n",ucSSI);
            break;
        case AVL_DVBSX:
        case AVL_ISDBT:
        case AVL_DVBC: 
            /* the range for returned signal_strength is 0 to 100 */
            r |= AVL_Demod_GetSSI(&signal_strength, uiChipNo);
            ucSSI = signal_strength*100/65535;
            //PRINTF("SSI is %d\n",ucSSI);
            *pStrength=ucSSI;
            break;
        default:
            r = AVL_EC_GENERAL_FAIL;
            break;
    }
    
    return (r);
}

AVL_ErrorCode get_SQI_info(int uiChipNo,unsigned short *pSQI)
{
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_uint16 signal_quality = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;

    
    /******** get SQI *******/
    /* the range for returned signal_quality is 0 to 100 */
    r = AVL_Demod_GetSQI(&signal_quality, uiChipNo);
    //PRINTF("SQI is %d\n",signal_quality);
    *pSQI=signal_quality;
    
    return (r);
}

#ifdef TEST_DRIVER
static AVL_ErrorCode get_SNR_info(int uiChipNo)
{
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_uint32 snr_dbx100 = 0;//value: 100 times as actual SNR
    //AVL_uint32 uiChipNo = g_ChipNo;
    
    /******** get SNR *******/
    /* the returned value of snr_dbx100 is 100 times as actual SNR */
    r = AVL_Demod_GetSNR(&snr_dbx100, uiChipNo);
    //PRINTF("SNR is %f\n",(float)snr_dbx100/100);
    
    return (r);
}

static AVL_ErrorCode get_PER_info(int uiChipNo)
{
    AVL_ErrorCode r = AVL_EC_OK;
    AVL_uint32 per_1e9 = 0;
    //AVL_uint32 uiChipNo = g_ChipNo;
    
    /******** get PER *******/
    /*the returned value of per_1e9 is 1e9 times as actual PER*/
    r = AVL_Demod_GetPER(&per_1e9, uiChipNo);
	if(per_1e9!=0)
	{
    PRINTF("******PER******** is %f\n",(float)per_1e9/1e9);
	}
	else
     PRINTF("PER is %f\n",(float)per_1e9/1e9);
    return (r);
}

static void DVB_Tx_locksignal_example(int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16 BandWidth_Khz)
{
    AVL_uint16 index = 0;
    AVL_uchar nLockFlag = 0;
    for(;index < g_nChannel_ts_total[uiChipNo]; index++)
    {
        nLockFlag = 0;
        if(global_channel_ts_table[uiChipNo][index].channel_type == AVL_DVBTx_Standard_T)//DVB-T signal..
        {
            AVL_LockChannel_T(uiChipNo,Freq_Khz,BandWidth_Khz,global_channel_ts_table[uiChipNo][index].dvbt_hierarchy_layer);
        }
        else if(global_channel_ts_table[uiChipNo][index].channel_type == AVL_DVBTx_Standard_T2)//DVB-T2 signal, do not process FEF...
        {
            AVL_LockChannel_T2( uiChipNo,Freq_Khz, BandWidth_Khz,global_channel_ts_table[uiChipNo][index].channel_profile, global_channel_ts_table[uiChipNo][index].data_plp_id);
        }

        AVL_Check_LockStatus(uiChipNo,&nLockFlag);
    }
    
    return;
}
#endif

///just for debug
static void AVL_PrintVersion(int uiChipNo)
{
    AVL_DemodVersion sVerInfo;
    //AVL_int32 uiChipNo = g_ChipNo ;

    AVL_Demod_GetVersion(&sVerInfo,uiChipNo);
    PRINTF("SDK Version,Major-Minor-Bulid:%d-%d-%d\n",\
    sVerInfo.stAPI.ucMajor,sVerInfo.stAPI.ucMinor,sVerInfo.stAPI.usBuild);

    PRINTF("Patch Version,Major-Minor-Bulid:%d-%d-%d\n",\
    sVerInfo.stPatch.ucMajor,sVerInfo.stPatch.ucMinor,sVerInfo.stPatch.usBuild);
}

#ifdef TEST_DRIVER
//Scan channel Example
static void AVL_DVBTxChannelScan_example(void)
{
        AVL_uint32 uiChannelStart=618000;//KHz
        AVL_uint32 uiChannelStop =691000;//KHz
        AVL_uint32 uiChannelUse =0;
        //Channel Scan    
        for(uiChannelUse=uiChannelStart;uiChannelUse<uiChannelStop;uiChannelUse=uiChannelUse+8000)
          {
             AVL_ScanChannel_Tx(uiChannelUse, 8*1000); 
          }
}
#endif

/*
    ||=====                                                    ====            ====
    ||       \\                                     ||         ||\\            //||
    ||        ||                                    ||         || \\          // ||
    ||       //                                     ||         ||  \\        //  ||
    ||=====         //===\\     //===\\       //====||         ||   \\      //   ||   //===\\ 
    ||       \\    ||=====//   ||     ||     ||     ||         ||    \\    //    ||  ||=====//
    ||        \\   ||          ||     ||     ||     ||         ||     \\  //     ||  ||
    ||         \\   \\====//    \\===//\\     \\===//\\        ||      \\//      ||   \\====//
*/
//****************************************************************************//
//****************************************************************************//
//       User can ignore the detailed implementation in the above functions.  //
//       Just need to invoke above functions as main() function does.         //
//****************************************************************************//
//****************************************************************************//
AVL_ErrorCode AVL6762_get_dataPLPs( int uiChipNo,AVL_uint32 Freq_Khz,AVL_uint16  BandWidth_Khz,AVL_uchar *paPLPIds, AVL_uchar *pnum_plp)
{
	int return_code = 0;
    int i,j;

    AVL_CheckPLP(uiChipNo,0,0);

    for (i=0,j=0;i<g_nChannel_ts_total[uiChipNo];++i) {
        if (global_channel_ts_table[uiChipNo][i].channel_type==AVL_DVBTx_Standard_T2) {
            paPLPIds[i] = global_channel_ts_table[uiChipNo][i].data_plp_id;
            ++j; 
        }
    }
    *pnum_plp=j;

	return return_code;
}
AVL_ErrorCode AVL6762_Init(void *pDev,AVL_DemodMode eStartupMode,int uiChipNo)
{
    int return_code = AVL_EC_OK;

    //Open  I2C device. IBSP functions should be customized according specific application platform
    return_code=AVL_IBSP_Initialize();
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to initialize the BSP!\n");
        return return_code;
    }

//Reset Demod
//======================================================//
    return_code=AVL_IBSP_Reset();
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to Resed demod via BSP!\n");
        return return_code;
    }
//======================================================//

// initialize demod and tuner
//======================================================//
    return_code = AVL_Init(pDev, eStartupMode,uiChipNo);
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to Init demod!\n");
        return return_code;
    }
    AVL_PrintVersion(uiChipNo);
//======================================================//



// DVBTx example
//======================================================//
    //Set demod work mode to DVB-Tx
    AVL_SetWorkMode(uiChipNo,eStartupMode); 
    return 0;
}

//mode: 0-sleep, 1-active, 2-sleep
AVL_ErrorCode AVL6762_SetTunerPowerMode(int uiChipNo,int mode)
{
	//AVL_uint32 uiChipNo = g_ChipNo;
	int return_code = AVL_EC_OK;


	if(global_tuner_t_c[uiChipNo].fpSetPowerMode != NULL)
	{
        // Open the I2C bus for tuner
        AVL_Demod_I2CBypassOn(uiChipNo);
		return_code = global_tuner_t_c[uiChipNo].fpSetPowerMode(&global_tuner_t_c[uiChipNo], mode);
        // Close the I2C bus to avoid interference
        AVL_Demod_I2CBypassOff(uiChipNo);
		if(return_code!=AVL_EC_OK)
		{
			PRINTF("[AVL6762_SetTunerPowerMode] Failed!\n");
		}           
	}

	
	return return_code;
}

AVL_ErrorCode AVL6762_Switch_Loopthrough(int uiChipNo,int bEnableLoogthrough)
{
	//AVL_uint32 uiChipNo = g_ChipNo;
	int return_code = AVL_EC_OK;


	if(global_tuner_t_c[uiChipNo].fpSetLoopthrough != NULL)
	{
        // Open the I2C bus for tuner
        AVL_Demod_I2CBypassOn(uiChipNo);
		return_code = global_tuner_t_c[uiChipNo].fpSetLoopthrough(&global_tuner_t_c[uiChipNo], bEnableLoogthrough);
        // Close the I2C bus to avoid interference
        AVL_Demod_I2CBypassOff(uiChipNo);
		if(return_code!=AVL_EC_OK)
		{
			PRINTF("[AVL6762_Switch_Loopthrough] Failed!\n");
		}           
	}

	
	return return_code;
}

AVLFE_CTRL_T *avlfe_get_cur_dev(unsigned short usSlaveAddr)
{
    unsigned int uiChipNo=0;
    unsigned int xAddr;

    xAddr=usSlaveAddr & 0xFF;

    do {
        if (xAddr == gstChipInternalArray[uiChipNo].usI2CAddr) {
            break;
        }
        ++uiChipNo;
        if (xAddr == gstChipInternalArray[uiChipNo].usI2CAddr) {
            break;
        }
        uiChipNo = (usSlaveAddr & 0xFF00)==0?0:1;
    } while (0);
    if (!gstChipInternalArray[uiChipNo].pDev) {
        printk("Uninitial pDev of dev%d usSlaveAddr=0x%x",uiChipNo,usSlaveAddr);
    }
    return gstChipInternalArray[uiChipNo].pDev;
}


#ifdef TEST_DRIVER
int main(void)
{
    int return_code = AVL_EC_OK;
    AVL_uchar nLockFlag = 0;
    AVL_int32 uiChipNo = g_ChipNo ;

    //Open  I2C device. IBSP functions should be customized according specific application platform
    return_code=AVL_IBSP_Initialize(I2C_SERVER_IP,I2C_SERVER_PORT,nullptr,0);
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to initialize the BSP!\n");
        return return_code;
    }



//Reset Demod
//======================================================//
    return_code=AVL_IBSP_Reset();
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to Resed demod via BSP!\n");
        return return_code;
    }
//======================================================//




// initialize demod and tuner
//======================================================//
    return_code=AVL_Init();
    if(return_code!=AVL_EC_OK)
    {
        PRINTF("Failed to Init demod!\n");
        return return_code;
    }
    AVL_PrintVersion();
//======================================================//



// DVBTx example
//======================================================//
    //Set demod work mode to DVB-Tx
    AVL_SetWorkMode(uiChipNo,AVL_DVBTX);
    //DVBTx Channel Scan Functions
    AVL_ScanChannel_Tx(uiChipNo,586*1000, 8*1000); 
    DVB_Tx_locksignal_example(uiChipNo,586*1000, 8*1000);
	AVL_LockChannel_T2(uiChipNo,586*1000, 8*1000,0,0);
//======================================================//

/*

// DVBSx example
//======================================================//
    //Set demod work mode to DVB-Sx
    AVL_SetWorkMode(AVL_DVBSX);
   // DiseqcExamples();
   // BlindScanExamples();
    AVL_LockChannel_DVBSx(1000*1000,30*1000);
    AVL_Check_LockStatus(&nLockFlag);
//======================================================//


// DVBC example
//======================================================//
    //Set demod work mode to DVB-C
    AVL_SetWorkMode(AVL_DVBC);
    AVL_LockChannel_DVBC(666*1000,6875);
    AVL_Check_LockStatus(&nLockFlag);
//======================================================//



// ISDBT example
//======================================================//
    //Set demod work mode to ISDBT
    AVL_SetWorkMode(AVL_ISDBT);
    AVL_LockChannel_ISDBT(666*1000,6000);
    AVL_Check_LockStatus(&nLockFlag);
//======================================================//
*/

    //get lock status to determine whether it's needed to get signal status
    AVL_Check_LockStatus(uiChipNo,&nLockFlag);
    if(nLockFlag == 1)
    {
        for(;;)
        {
			      AVL_Check_LockStatus(uiChipNo,&nLockFlag);
                  AVL_IBSP_Delay(1000);
        //========get SSI===========================================//
                  get_SSI_info(uiChipNo);
                
        //========get SQI===========================================//
                  get_SQI_info(uiChipNo);
                
        //========get SNR===========================================//
                  get_SNR_info(uiChipNo);
                
        //========get PER===========================================//
                  get_PER_info(uiChipNo);

        //========DVBTxChannelScan==================================//
        }        
    }
    //for(;;)
    //{
    //    AVL_DVBTxChannelScan_example();
    //}
    return (return_code);
}
#endif


