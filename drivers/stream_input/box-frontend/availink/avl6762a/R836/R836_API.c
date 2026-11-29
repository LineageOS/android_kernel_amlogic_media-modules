
#include "R836_API.h"
#include "../src/AVL_Demod.h"


struct AVL_Tuner * pTuner_ForR836;

AVL_uint32 R836_Initialize(struct AVL_Tuner * pTuner )
{
    R836_ErrCode r = R836_RT_Success;
    pTuner_ForR836 = pTuner;
    r = R836_Init();
    if (r != R836_RT_Success)
    {
        return 1;
    }

    return 0;
}

AVL_uint32 R836_Lock(struct AVL_Tuner * pTuner )
{
    R836_ErrCode r = R836_RT_Success;
    R836_Set_Info R836_INFO;
    pTuner_ForR836 = pTuner;

    R836_INFO.RF_KHz = pTuner->uiRFFrequencyHz/1000;

    if(pTuner->eDTVMode == DTVMode_DVBTX)
    {
        if(pTuner->uiBandwidthHz == 8*1000*1000)
        {
            R836_INFO.R836_Standard = R836_DVB_T_8M_IF_5M;
        }
        else if(pTuner->uiBandwidthHz == 7*1000*1000)
        {
            R836_INFO.R836_Standard = R836_DVB_T2_7M_IF_5M;
        }
        else if(pTuner->uiBandwidthHz == 6*1000*1000)
        {
            R836_INFO.R836_Standard = R836_DVB_T2_6M_IF_5M;
        }
        else if(pTuner->uiBandwidthHz == 1700*1000)
        {
            R836_INFO.R836_Standard = R836_DVB_T2_1_7M_IF_5M;
        } else {
            R836_INFO.R836_Standard = R836_DVB_T_8M_IF_5M;
        }
    }
    else if(pTuner->eDTVMode == DTVMode_ISDBT)
    {
        if(pTuner->uiBandwidthHz == 6*1000*1000)
        {
            R836_INFO.R836_Standard = R836_ISDB_T_IF_5M;
        } else {
            R836_INFO.R836_Standard = R836_DVB_T_8M_IF_5M;
        }
    }
    else if(pTuner->eDTVMode == DTVMode_DVBC)
    {
        if (pTuner->bJ83B) {
            R836_INFO.R836_Standard = R836_J83B_IF_5M;
        } else 
        if (pTuner->uiBandwidthHz <= 6 * 1000 * 1000)
        {
            R836_INFO.R836_Standard = R836_DVB_C_6M_IF_5M;
        }
        else //if(pTuner->uiBandwidthHz <= 8*1000*1000)
        {
            R836_INFO.R836_Standard = R836_DVB_C_8M_IF_5M;
        }
    }
	else if (pTuner->eDTVMode == DTVMode_DTMB)
	{
		if(pTuner->uiBandwidthHz == 8*1000*1000)
		{
			R836_INFO.R836_Standard = R836_DTMB_8M_IF_5M;
		}else
		{
			R836_INFO.R836_Standard = R836_DTMB_6M_IF_5M;
		}
	}
    else
    {
        R836_INFO.R836_Standard = R836_DVB_T_8M_IF_5M;
    }

    R836_INFO.R836_ClkOutMode = R836_CLK_OUT_OFF;
    R836_INFO.R836_IfAgc_Select = R836_IF_AGC1;
    R836_INFO.R836_LT = R836_LT_OFF;

    r = R836_SetPllData(R836_INFO);
    if (r != R836_RT_Success)
    {
        return 1;
    }
    return 0;
}

AVL_uint32 R836_GetLockStatus(struct AVL_Tuner * pTuner)
{
    R836_I2C_LEN_TYPE i2c_para;

    pTuner_ForR836 = pTuner;

    i2c_para.RegAddr = 0x00;
    i2c_para.Len     = 3;
    if(R836_I2C_Read_Len(&i2c_para) != R836_RT_Success)
    {
        return 1;
    }

    if( (i2c_para.Data[2] & 0x40) == 0x00 ) 
    {
        pTuner->ucTunerLocked = 0;
    }
    else
    {
        pTuner->ucTunerLocked = 1;
    }

    return 0;
}

//#include "stdio.h"
AVL_uint32  R836_GetRFStrength(AVL_Tuner *pTuner, AVL_int32 *power)
{
    R836_ErrCode r;
    R836_RF_Gain_Info R836_rf_gain;
    AVL_uint16 signal_strength[10] = {0};
    AVL_uint16 signal_strength_average = 0;
    AVL_uint16 temp = 0;   


    r = R836_GetRfGain(&R836_rf_gain);
    if (r != R836_RT_Success)
    {
        return R836_RT_Fail;
    }
   // printf("RF_gain_comb = %d\n",R836_rf_gain.RF_gain_comb);

    if (R836_rf_gain.RF_gain_comb < 600)
    {
    //  printf("RF_gain_comb = %d\n",R836_rf_gain.RF_gain_comb);
      *power = 11 - (R836_rf_gain.RF_gain_comb/10);
    }
    else
    {
        for (temp = 0; temp < 10; temp++)
        {
            AVL_Demod_GetSSI(&signal_strength[temp], 0);
            signal_strength_average += signal_strength[temp]/10;

        }
      //printf("aagc = %d\n",signal_strength_average);
     // *power = ((signal_strength_average - 37188) >> 9) - 80;
         *power = ((signal_strength_average - 38870) >> 8) - 79;
		 if(signal_strength_average >= 50000)
		 { 
           *power = 11 - (R836_rf_gain.RF_gain_comb/10); 
		 }
    }
     
    return 0;
}

AVL_uint32  R836_SetPowerMode(AVL_Tuner *pTuner, AVL_int32 mode)
{
    pTuner_ForR836 = pTuner;
    switch (mode) {
    case 1:
        R836_WakeUp();
        break;
    case 2:
        R836_Standby(R836_LT_ON);
        break;
    }
    return 0;
}

AVL_uint32  R836_SetLoopthrough(AVL_Tuner *pTuner, AVL_int32 bEnable)
{
    pTuner_ForR836 = pTuner;

    if(R836_Loopthrough(bEnable)){
        return 0;
    } else {
        return -1;
    }
}

