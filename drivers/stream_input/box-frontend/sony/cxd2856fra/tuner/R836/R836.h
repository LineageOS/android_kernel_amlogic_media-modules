//#include "..\stdafx.h"
#ifndef  _R836_H_ 
#define _R836_H_

#define R836_VERSION   "R836_v2.9G"    
#define R836_VER_NUM   9

#include <linux/stddef.h>
#include "R836_I2C.h"
//----------------------------------------------------------//
//                   Type Define                                    //
//----------------------------------------------------------//
typedef unsigned char UINT8;
typedef unsigned short UINT16;
typedef unsigned int UINT32;
typedef signed int INT32;
//#define UINT8  unsigned char
//#define UINT16 unsigned short
//#define UINT32 unsigned long
//#define INT32 signed int

//----------------------------------------------------------//
//                   Define                                            //
//----------------------------------------------------------//

#define R836_INIT_LT_ON                       R836_FALSE      //if(desire LT enable after init), set to TRUE 
#define R836_DTV_EXT_LNA                            R836_FALSE      //if(use external LNA), set to TRUE
#if(R836_DTV_EXT_LNA==R836_TRUE)
    #define R836_DTV_VHF_ACI2_ENHANCE         R836_FALSE //do not change this setting
	#define DTV_LTE_ONE_EQ						R836_FALSE  //do not change this setting
#else
    #define R836_DTV_VHF_ACI2_ENHANCE         R836_FALSE 
	#define DTV_LTE_ONE_EQ						R836_TRUE
#endif

//--------------------------------Xtal setting --------------------------------------- //
// Support 16MHz Xtal, or 16/24/27MHz clock from other device.               //
// 1. if single Xtal application, only 16Mhz Xtal can be used!!                      //
// 2. share Xtal application and clock from other device, can use 16/24/27M  //
//--------------------------------------------------------------------------------------//
#define R836_Xtal	                             16000       //change the value when change clock input frequency
#define R836_SHARE_XTAL_OUT     R836_FALSE     //if(share Xtal application), set to TRUE
#define R836_INIT_SMALL_XTAL_CAP   R836_FALSE      //if(share Xtal & tuner as slave), set to TRUE

//Regular Define
#define R836_REG_NUM         32
#define R836_TF_HIGH_NUM  7  
#define R836_TF_MID_NUM    8
#define R836_TF_LOW_NUM   8
#define R836_TF_LOWEST_NUM   8
#define R836_RING_POWER_FREQ  115000
#define R836_IMR_IF              5300         
#define R836_IMR_TRIAL       9

//----------------------------------------------------------//
//                   Internal Structure                            //
//----------------------------------------------------------//
typedef struct _R836_Sys_Info_Type
{
	UINT8          BW;
	UINT8		    V17M; 
	UINT8		    HPF_COR;
	UINT8          FILT_EXT_ENA;
	UINT8          FILT_EXT_WIDEST;
	UINT8          FILT_EXT_POINT;
	UINT8          LNA_DET_MODE; 
	//UINT8          RF_DISCHARGE;
	UINT8          HPF_NOTCH;
	UINT8          NA_DISCHARGE;
	UINT8          AGC_CLK;
	UINT8		    FILT_COMP;
	UINT8		    FILT_CUR;  
	UINT8		    FILT_3DB; 
	UINT8		    SWBUF_CUR;  
	UINT8          TF_CUR;              
	UINT8		    RF_BUF_CUR;  
	UINT8		    LNA_CUR;  
	UINT8		    SD_IM;  
	UINT8          SWCAP_CLK;
	UINT8		    NA_PWR_DET;  
	UINT16		IF_KHz;
	UINT16	    FILT_CAL_IF;
}R836_Sys_Info_Type;

typedef struct _R836_Freq_Info_Type
{
	UINT8		RF_POLY;
	UINT8		LNA_BAND;
	UINT8		LPF_CAP;
	UINT8		LPF_NOTCH;
    UINT8      XTAL_POW0;
	UINT8      CP_CUR;
	UINT8		IMR_MEM;
	UINT8      Q_CTRL;   
}R836_Freq_Info_Type;

typedef struct _R836_SysFreq_Info_Type
{
	UINT8		LNA_TOP;
	UINT8		LNA_VTH_L;
	UINT8		MIXER_TOP;
	UINT8		MIXER_VTH_L;
	UINT8      RF_TOP;
	UINT8      NRB_TOP;
	UINT8      NRB_BW;
	UINT8      BYP_LPF;
	UINT8      LNA_DISCHARGE;
	UINT8      NRB_TOP_ADDER;
	UINT8      RF_DISCHARGE;
	UINT8      TEMP;         //no use
}R836_SysFreq_Info_Type;

typedef struct _R836_Cal_Info_Type
{
	UINT8		FILTER_6DB;
	UINT8		MIXER_AMP_GAIN;
	UINT8		MIXER_BUFFER_GAIN;
	UINT8		LNA_GAIN;
	UINT8		LNA_POWER;
	UINT8		RFBUF_OUT;
}R836_Cal_Info_Type;

typedef struct _R836_SectType
{
	UINT8   Phase_Y;
	UINT8   Gain_X;
	UINT8   Iqcap;
	UINT8   Value;
}R836_SectType;

typedef struct _R836_TF_Result
{
	UINT8   TF_Set;
	UINT8   TF_Value;
}R836_TF_Result;

typedef enum _R836_TF_Band_Type
{
    R836_TF_HIGH = 0,
	R836_TF_MID,
	R836_TF_LOW
}R836_TF_Band_Type;

typedef enum _R836_TF_Type
{
	R836_TF_NARROW = 0,             //270n/68n   (ISDB-T, DVB-T/T2)
    R836_TF_BEAD,                        //Bead/68n   (DTMB)
	R836_TF_BEAD_TERR,              //Bead/68n   (ISDB-T, DVB-T/T2)
	R836_TF_NARROW_ATV_LIN,  //270n/68n   (ATV)
	R836_TF_BEAD_LIN,                 //Bead/68n   (ATV)
	R836_TF_NARROW_ATSC,        //270n/68n   (ATSC, DVB-C, J83B)
	R836_TF_BEAD_LIN_ATSC,      //Bead/68n   (ATSC, DVB-C, J83B)
	R836_TF_SIZE
}R836_TF_Type;

typedef enum _R836_UL_TF_Type
{
	R836_UL_USING_BEAD = 0,            
    R836_UL_USING_270NH,                      
}R836_UL_TF_Type;

typedef enum _R836_Cal_Type
{
	R836_IMR_CAL = 0,
	R836_IMR_LNA_CAL,
	R836_TF_CAL,
	R836_TF_LNA_CAL,
	R836_LPF_CAL,
	R836_LPF_LNA_CAL
}R836_Cal_Type;

typedef enum _R836_BW_Type
{
	R836_BW_6M = 0,
	R836_BW_7M,
	R836_BW_8M,
	R836_BW_1_7M,
	R836_BW_10M,
	R836_BW_200K
}R836_BW_Type;

enum R836_XTAL_PWR_VALUE
{
	R836_XTAL_NOR_LOWEST = 0,
    R836_XTAL_NOR_LOW,
    R836_XTAL_NOR_HIGH,
    R836_XTAL_NOR_HIGHEST,
    R836_XTAL_GM3V_HIGHEST,
    R836_XTAL_GM3V_STRONG,
	R836_XTAL_CHECK_SIZE
};

typedef enum _R836_Rafael_Chip_Type  //Don't modify chip list
{
	R840=0,
	R836,
	R840_R,
	R836_R,
}R836_Rafael_Chip_Type;

//----------------------------------------------------------//
//                   R836 Public Parameter                     //
//----------------------------------------------------------//
typedef enum _R836_ErrCode
{
	R836_RT_Success = true,
	R836_RT_Fail    = false
}R836_ErrCode;

typedef enum _R836_Standard_Type  //Don't remove standand list!!
{
	//ATV normal IF (prefer to use)
	R836_MN_5100 = 0,                     //for NTSC_MN, PAL_M (IF=5.1M)
	R836_MN_5800,                           //for NTSC_MN, PLA_M (IF=5.8M)
	R836_PAL_I,                                //for PAL-I
	R836_PAL_DK,                            //for PAL DK 
	R836_PAL_B_7M,                        //for PAL-B 7M
	R836_PAL_BGH_8M,                   //for PAL G/H 8M
	R836_SECAM_L,                         //for SECAM L
	R836_SECAM_L1,                        //for SECAM L'
	R836_SECAM_L1_INV,  
	//ATV CIF=5M (not prefer to use)
	R836_MN_CIF_5M,                      //for NTSC_MN, PLA_M (CIF=5.0M)
	R836_PAL_I_CIF_5M,                  //for PAL-I (CIF=5.0M)
	R836_PAL_DK_CIF_5M,              //for PAL DK (CIF=5M)
	R836_PAL_B_7M_CIF_5M,          //for PAL-B 7M (CIF=5M)
	R836_PAL_BGH_8M_CIF_5M,     //for PAL G/H 8M (CIF=5M)
	R836_SECAM_L_CIF_5M,           //for SECAM L (CIF=5M)
	R836_SECAM_L1_CIF_5M,          //for SECAM L' (CIF=5M)
	R836_SECAM_L1_INV_CIF_5M,                        //(CIF=5M)
	R836_ATV_SIZE,
	//DTV
	R836_DVB_T_6M = R836_ATV_SIZE,  
	R836_DVB_T_7M,
	R836_DVB_T_8M, 
    R836_DVB_T2_6M,       //IF=4.57M
	R836_DVB_T2_7M,       //IF=4.57M
	R836_DVB_T2_8M,       //IF=4.57M
	R836_DVB_T2_1_7M,
	R836_DVB_T2_10M,
	R836_DVB_C_8M,
	R836_DVB_C_6M, 
	R836_J83B,
	R836_ISDB_T_4063,           //IF=4.063M
	R836_ISDB_T_4570,           //IF=4.57M
	R836_DTMB_8M_4570,      //IF=4.57M
	R836_DTMB_6M_4500,      //IF=4.5M, BW=6M
	R836_ATSC,  
	//DTV IF=5M
	R836_DVB_T_6M_IF_5M,
	R836_DVB_T_7M_IF_5M,
	R836_DVB_T_8M_IF_5M,
	R836_DVB_T2_6M_IF_5M,
	R836_DVB_T2_7M_IF_5M,
	R836_DVB_T2_8M_IF_5M,
	R836_DVB_T2_1_7M_IF_5M,
	R836_DVB_C_8M_IF_5M,
	R836_DVB_C_6M_IF_5M, 
	R836_J83B_IF_5M,
	R836_ISDB_T_IF_5M,            
	R836_DTMB_8M_IF_5M,     
	R836_DTMB_6M_IF_5M,     
	R836_ATSC_IF_5M,  
	R836_FM,
	R836_STD_SIZE,
}R836_Standard_Type;


typedef enum _R836_LoopThrough_Type
{
	R836_LT_ON = R836_TRUE,
	R836_LT_OFF= R836_FALSE
}R836_LoopThrough_Type;

typedef enum _R836_GPIO_Type
{
	R836_HI_SIG = R836_TRUE,
	R836_LO_SIG = R836_FALSE
}R836_GPIO_Type;

typedef enum _R836_ClkOutMode_Type
{
	R836_CLK_OUT_OFF = 0,
	R836_CLK_OUT_ON
}R836_ClkOutMode_Type;

typedef enum _R836_RF_Gain_TYPE
{
	R836_RF_AUTO = 0,
	R836_RF_MANUAL
}R836_RF_Gain_TYPE;

typedef enum _R836_Xtal_Div_TYPE
{
	R836_XTAL_DIV1 = 0,
	R836_XTAL_DIV2
}R836_Xtal_Div_TYPE;

typedef enum _R836_IfAgc_Type
{
	R836_IF_AGC1 = 0,
	R836_IF_AGC2
}R836_IfAgc_Type;

typedef struct _R836_Set_Info
{
	UINT32                              RF_KHz;
	R836_Standard_Type           R836_Standard;
	R836_LoopThrough_Type    R836_LT;
	R836_ClkOutMode_Type     R836_ClkOutMode;
	R836_IfAgc_Type               R836_IfAgc_Select; 
}R836_Set_Info;

typedef struct _R836_RF_Gain_Info
{
	UINT16   RF_gain_comb;
	UINT8   RF_gain1;
	UINT8   RF_gain2;
	UINT8   RF_gain3;
}R836_RF_Gain_Info;

typedef enum _R836_Xtal_Cap_TYPE
{
	R836_XTAL_CAP_LARGE = 0,
	R836_XTAL_CAP_SMALL
}R836_Xtal_Cap_TYPE;

typedef enum _R836_Vga_Mode_TYPE
{
	R836_VGA_AUTO = 0,
	R836_VGA_MANUAL
}R836_Vga_Mode_TYPE;

//----------------------------------------------------------//
//                   R836 Public Function                       //
//----------------------------------------------------------//
#define R836_Delay_MS	mdelay

R836_ErrCode R836_Init(void);
R836_ErrCode R836_SetPllData(R836_Set_Info R836_INFO);
R836_ErrCode R836_SetPllData_AutoSearch(R836_Set_Info R836_INFO);
R836_ErrCode R836_Standby(R836_LoopThrough_Type R836_LoopSwitch);
R836_ErrCode R836_WakeUp(void);
R836_ErrCode R836_GPIO(R836_GPIO_Type R836_GPIO_Conrl);
R836_ErrCode R836_GetRfGain(R836_RF_Gain_Info *pR836_rf_gain);
R836_ErrCode R836_RfGainMode(R836_RF_Gain_TYPE R836_RfGainType);
R836_ErrCode R836_SetXtalIntCap(R836_Xtal_Cap_TYPE R836_XtalCapType);
R836_ErrCode R836_VgaCtrl(R836_Vga_Mode_TYPE R836_VgaModeType, UINT8 u1ManualCode);
R836_ErrCode R836_GetRfRssi(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RfLevelDbm, UINT8 *fgRfMaxGain);
UINT8 R836_PLL_Lock(void);
R836_ErrCode R836_GetIfRssi(INT32 *VgaGain);
R836_ErrCode R836_GetTotalRssi(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RssiDbm);
R836_ErrCode R836_GetTotalRssiX1000(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RssiDbmX1000);
R836_ErrCode R836_SetIfFreq(UINT16 IF_KHz, UINT32 RF_KHz, R836_Standard_Type u1SystemStd);
R836_ErrCode R836_SetLpfBw(UINT8 LPF_BW);
R836_ErrCode R836_SetLpfOffset(UINT8 LPF_Offset);
R836_ErrCode R836_SetHpfOffset(UINT8 HPF_Offset);
R836_ErrCode R836_SetIfLpf(UINT32 LPF_Cor_Freq);
R836_ErrCode R836_SetLnaTop(UINT8 LNA_Top);
R836_ErrCode R836_Loopthrough(int bEnable);

extern UINT8   R836_Initial_done_flag[2];  
extern UINT8   R836_IMR_done_flag[2];    
#endif