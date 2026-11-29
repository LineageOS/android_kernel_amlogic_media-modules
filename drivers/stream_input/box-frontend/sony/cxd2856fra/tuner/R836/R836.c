//-----------------------------------------------------//
//
// Filename: R836.c
//
// This file is R836 tuner driver
// Copyright 2013 by Rafaelmicro., Inc.
// Author: Jason Wang
//-----------------------------------------------------//

#include "R836_I2C.h"
#include "R836.h"
#include "sony_tuner_r836.h"

#define  ADC_MULTI_READ  1
UINT32 R836_ADC_READ_DELAY = 2;
UINT8  R836_ADC_READ_COUNT = 1;
UINT8  R836_VGA_DELAY = 5;
UINT8  R836_FILTER_DELAY = 3;
UINT8 R836_iniArray[R836_REG_NUM] = { 0x02, 0x44, 0x40, 0x40, 0x05,
    //   0x00, 0x01, 0x02, 0x03, 0x04

    0x69, 0x17, 0x75, 0x40, 0x40, 0x06, 0x08, 0x89, 0xA4,   //R7[7]=0, clk out
    //     0x05  0x06  0x07  0x08  0x09  0x0A  0x0B  0x0C  0x0D

#if(R836_INIT_SMALL_XTAL_CAP==R836_TRUE)
    0x95, 0x9C, 0x73, 0x02, 0x72, 0x20, 0x0B, 0xAA, 0xAA,
#else
    0x95, 0x9C, 0x73, 0x02, 0x72, 0x00, 0x0B, 0xAA, 0xAA,  //LO=115.33M
    //     0x0E  0x0F  0x10  0x11  0x12  0x13  0x14  0x15  0x16
#endif
#if(R836_INIT_LT_ON==R836_TRUE)
    0x90, 0x30, 0x40, 0x87, 0xC2, 0x25, 0x30, 0x26, 0x47 };
#else
    0xB0, 0x30, 0x40, 0x87, 0xC2, 0x25, 0x30, 0x26, 0x47 };
//     0x17  0x18  0x19  0x1A  0x1B  0x1C  0x1D  0x1E  0x1F
#endif

UINT8 R836_ADDRESS = 0x34;
UINT8 R836_Chip = R836_R;
UINT8 R836_XtalDiv[2] = { R836_XTAL_DIV2, R836_XTAL_DIV2 };
UINT8 R836_SetTfType[2] = { R836_TF_BEAD, R836_TF_BEAD };   //Depend on HW
UINT8 R836_DetectTfType[2] = { R836_UL_USING_BEAD, R836_UL_USING_BEAD };
UINT8 R836_Fil_Cal_Gap[2] = { 8, 8 };
UINT32 R836_IF_HIGH = 8500;
UINT8 R836_Xtal_Pwr[2] = { R836_XTAL_GM3V_STRONG, R836_XTAL_GM3V_STRONG };
UINT8 R836_Xtal_Pwr_tmp[2] = { R836_XTAL_GM3V_STRONG, R836_XTAL_GM3V_STRONG };

//----------------------------------------------------------//
//                   Internal Parameters                    //
//----------------------------------------------------------//

UINT8 R836_Array[2][32];
R836_SectType R836_IMR_Data[2][5] = { {
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 }
    }, {
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 }
    } }; //Please keep this array data for standby mode.
R836_I2C_TYPE  R836_I2C[2];
R836_I2C_LEN_TYPE R836_I2C_Len[2];

static int R836_bLoopthrough[2] = { 0, 0 };

UINT8  R836_IMR_point_num[2];
UINT8  R836_Initial_done_flag[2] = { R836_FALSE, R836_FALSE };
UINT8  R836_IMR_done_flag[2] = { R836_FALSE, R836_FALSE };
UINT8  R836_Bandwidth[2] = { 0x00, 0x00 };
UINT8  R836_Lpf_Lsb[2] = { 0, 0 };
UINT8  R836_Fil_Cal_flag[2][R836_STD_SIZE];
static UINT8 R836_Fil_Cal_BW[2][R836_STD_SIZE];
static UINT8 R836_Fil_Cal_code[2][R836_STD_SIZE];
static UINT8 R836_Fil_Cal_LpfLsb[2][R836_STD_SIZE];
static R836_Standard_Type R836_pre_standard[2] = { R836_STD_SIZE, R836_STD_SIZE };
static UINT8 R836_IMR_Cal_Type[2] = { R836_IMR_CAL, R836_IMR_CAL };
static UINT8 R836_SBY[2][R836_REG_NUM];

//0: L270n/68n(ISDB-T, DVB-T/T2)
//1: Bead/68n(DTMB)
//2: Bead/68n(ISDB-T, DVB-T/T2)
//3: L270n/68n(ATV)
//4: Bead/68n(DTMB+ATV)
//5: L270n/68n(ATSC, DVB-C, J83B)
//6: Bead/68n(ATSC, DVB-C, J83B)
UINT32 R836_LNA_HIGH_MID[R836_TF_SIZE] = { 612000, 612000, 612000, 612000, 612000, 500000, 500000 };
UINT32 R836_LNA_MID_LOW[R836_TF_SIZE] = { 388000, 388000, 348000, 348000, 348000, 300000, 300000 };
UINT32 R836_LNA_LOW_LOWEST[R836_TF_SIZE] = { 164000, 164000, 148000, 124000, 124000, 156000, 156000 };

UINT32 R836_TF_Freq_High[R836_TF_SIZE][R836_TF_HIGH_NUM] =
{  	 { 784000, 776000, 744000, 712000, 680000, 648000, 616000 },
    { 784000, 776000, 744000, 712000, 680000, 648000, 616000 },
    { 784000, 776000, 744000, 712000, 680000, 648000, 616000 },
    { 784000, 776000, 744000, 712000, 680000, 648000, 616000 },
    { 784000, 776000, 744000, 712000, 680000, 648000, 616000 },
    { 784000, 776000, 680000, 608000, 584000, 536000, 504000 },
    { 784000, 776000, 680000, 608000, 584000, 536000, 504000 }
};
UINT32 R836_TF_Freq_Mid[R836_TF_SIZE][R836_TF_MID_NUM] =
{	  { 608000, 584000, 560000, 488000, 464000, 440000, 416000, 392000 },
    { 608000, 584000, 560000, 488000, 464000, 440000, 416000, 392000 },
    { 608000, 584000, 560000, 488000, 464000, 440000, 416000, 392000 },
    { 608000, 560000, 488000, 464000, 440000, 416000, 392000, 352000 },
    { 608000, 560000, 488000, 464000, 440000, 416000, 392000, 352000 },
    { 488000, 464000, 440000, 416000, 392000, 352000, 320000, 304000 },
    { 488000, 464000, 440000, 416000, 392000, 352000, 320000, 304000 }
};
UINT32 R836_TF_Freq_Low[R836_TF_SIZE][R836_TF_LOW_NUM] =
{    { 320000, 304000, 272000, 240000, 232000, 216000, 192000, 168000 },  //164~388
    { 320000, 304000, 272000, 240000, 232000, 216000, 192000, 168000 },  //164~388
    { 320000, 304000, 272000, 240000, 232000, 216000, 192000, 168000 },  //164~388
    { 256000, 240000, 232000, 192000, 160000, 152000, 144000, 128000 },  //124~348
    { 264000, 240000, 192000, 184000, 176000, 152000, 144000, 128000 },  //124~348
    { 280000, 248000, 232000, 216000, 192000, 176000, 168000, 160000 },  //156~300
    { 280000, 248000, 232000, 216000, 192000, 176000, 168000, 160000 }   //156~300
};
UINT32 R836_TF_Freq_Lowest[R836_TF_SIZE][R836_TF_LOWEST_NUM] =
{    { 160000, 120000, 104000, 88000, 80000, 72000, 56000, 48000 },
    { 160000, 120000, 104000, 88000, 80000, 72000, 56000, 48000 },
    { 160000, 120000, 104000, 88000, 80000, 72000, 56000, 48000 },
    { 120000, 96000,   88000,   80000, 72000, 64000, 56000, 48000 },
    { 104000, 96000,   88000,   80000, 72000, 64000, 56000, 48000 },
    { 136000, 120000, 104000, 88000, 72000, 64000, 56000, 48000 },
    { 128000, 120000, 104000, 96000, 80000, 72000, 64000, 56000 }
};


UINT8 R836_TF_Result_High[R836_TF_SIZE][R836_TF_HIGH_NUM] =
{    { 0x00, 0x01, 0x03, 0x04, 0x08, 0x0A, 0x0A },
    { 0x00, 0x01, 0x03, 0x04, 0x05, 0x07, 0x09 },
    { 0x00, 0x01, 0x03, 0x04, 0x08, 0x0A, 0x0A },
    { 0x00, 0x01, 0x03, 0x04, 0x05, 0x07, 0x09 },
    { 0x00, 0x01, 0x03, 0x04, 0x05, 0x07, 0x09 },
    { 0x00, 0x01, 0x05, 0x0A, 0x0C, 0x13, 0x19 },
    { 0x00, 0x01, 0x05, 0x0A, 0x0C, 0x13, 0x19 }
};
UINT8 R836_TF_Result_Mid[R836_TF_SIZE][R836_TF_MID_NUM] =
{    { 0x02, 0x03, 0x06, 0x09, 0x0D, 0x0F, 0x12, 0x15 },
    { 0x02, 0x03, 0x06, 0x09, 0x0D, 0x0F, 0x12, 0x15 },
    { 0x02, 0x03, 0x06, 0x09, 0x0D, 0x0F, 0x12, 0x15 },
    { 0x02, 0x06, 0x09, 0x0D, 0x0F, 0x12, 0x15, 0x19 },
    { 0x02, 0x06, 0x09, 0x0D, 0x0F, 0x12, 0x15, 0x19 },
    { 0x09, 0x0D, 0x0F, 0x12, 0x15, 0x19, 0x1E, 0x1F },
    { 0x09, 0x0D, 0x0F, 0x12, 0x15, 0x19, 0x1E, 0x1F }
};
UINT8 R836_TF_Result_Low[R836_TF_SIZE][R836_TF_LOW_NUM] =
{    { 0x00, 0x02, 0x04, 0x07, 0x0A, 0x0D, 0x13, 0x16 },
    { 0x00, 0x02, 0x04, 0x07, 0x0A, 0x0B, 0x0F, 0x16 },
    { 0x00, 0x02, 0x04, 0x07, 0x0A, 0x0D, 0x13, 0x16 },
    { 0x05, 0x07, 0x0A, 0x0F, 0x1A, 0x1A, 0x23, 0x2A },
    { 0x05, 0x08, 0x10, 0x13, 0x1A, 0x1A, 0x23, 0x2A },
    { 0x05, 0x08, 0x0C, 0x0E, 0x10, 0x14, 0x18, 0x1A },
    { 0x05, 0x08, 0x0C, 0x0E, 0x10, 0x14, 0x18, 0x1A },
};
UINT8 R836_TF_Result_Lowest[R836_TF_SIZE][R836_TF_LOWEST_NUM] =
{    { 0x00, 0x06, 0x0C, 0x15, 0x1C, 0x1F, 0x3C, 0x3F },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x08 },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x08 },
    { 0x06, 0x11, 0x15, 0x1C, 0x1F, 0x2F, 0x3C, 0x3F },
    { 0x04, 0x08, 0x08, 0x08, 0x10, 0x12, 0x13, 0x13 },
    { 0x06, 0x09, 0x0E, 0x18, 0x25, 0x2F, 0x3C, 0x3F },
    { 0x00, 0x04, 0x04, 0x08, 0x08, 0x10, 0x12, 0x13 }
};

UINT8  R836_TF[2] = { 0, 0 };

static UINT16 R836_Lna_Plain_Acc_Gain[5][25] =
{
    { 0, 13, 25, 46, 65,  84, 102, 120, 137, 156, 176, 189, 204, 222, 237, 247, 255, 266, 280, 294, 307, 321, 326, 338, 338 },
    { 0, 15, 27, 57, 90, 116, 139, 161, 181, 204, 228, 237, 246, 263, 276, 286, 293, 303, 310, 317, 322, 327, 326, 331, 335 },
    { 0, 14, 31, 57, 80, 103, 124, 145, 164, 184, 206, 214, 224, 242, 256, 266, 274, 284, 291, 299, 305, 311, 307, 312, 317 },
    { 0,   0,  9,  31, 53,  74,  92, 110, 127, 147, 166, 176, 187, 205, 219, 229, 236, 247, 255, 264, 271, 277, 280, 285, 285 },
    { 0,   0, 15, 30, 45,  57,  71,  85,   97, 110, 122, 133, 147, 167, 182, 195, 204, 216, 228, 240, 251, 262, 264, 274, 275 }
};

static UINT16 R836_Lna_Sharp_Acc_Gain[5][25] =
{
    { 105, 105, 105, 125, 145, 164, 182, 200, 218, 237, 258, 257, 258, 277, 291, 301, 309, 320, 320, 320, 320, 320, 326, 338, 338 },
    { 82,   82,   84, 105, 135, 159, 180, 201, 223, 244, 268, 268, 270, 287, 300, 310, 318, 327, 327, 327, 327, 327, 326, 331, 335 },
    { 104, 105, 104, 120, 137, 157, 174, 193, 210, 229, 248, 248, 251, 269, 282, 293, 300, 310, 310, 310, 310, 311, 307, 312, 317 },
    { 58,   60,   58,   80, 101, 122, 140, 159, 176, 195, 215, 215, 217, 235, 249, 259, 266, 277, 277, 277, 277, 277, 280, 285, 285 },
    { 89,   88,   89, 102, 115, 128, 140, 153, 165, 177, 189, 190, 192, 212, 228, 240, 249, 262, 262, 262, 262, 262, 264, 274, 275 }
};

static UINT16 R836_Lna_Pulse_Comp[5][4] =
{
    {  9, 25, 24, 24 },
    { 14, 40, 40, 39 },
    { 16, 35, 33, 31 },
    { 14, 21, 20, 20 },
    { 12, 18, 17, 17 }
};
//----------------------------------------------------------//
//                   Internal static struct                         //
//----------------------------------------------------------//
static R836_SysFreq_Info_Type  SysFreq_Info1[2];
static R836_Sys_Info_Type         Sys_Info1[2];
static R836_Freq_Info_Type       Freq_Info1[2];
//----------------------------------------------------------//
//                   Internal Functions                            //
//----------------------------------------------------------//
R836_ErrCode R836_TF_Check(void);
R836_ErrCode R836_Xtal_Check(void);
R836_ErrCode R836_InitReg(void);
R836_ErrCode R836_Cal_Prepare(UINT8 u1CalFlag);
R836_ErrCode R836_IMR(UINT8 IMR_MEM, BOOL IM_Flag);
R836_ErrCode R836_PLL(UINT32 LO_Freq, R836_Standard_Type R836_Standard);
R836_ErrCode R836_MUX(UINT32 LO_KHz, UINT32 RF_KHz, R836_Standard_Type R836_Standard);
R836_ErrCode R836_IQ(R836_SectType *IQ_Pont);
R836_ErrCode R836_IQ_Tree(UINT8 FixPot, UINT8 FlucPot, UINT8 PotReg, R836_SectType *CompareTree);
R836_ErrCode R836_CompreCor(R836_SectType *CorArry);
R836_ErrCode R836_CompreStep(R836_SectType *StepArry, UINT8 Pace);
R836_ErrCode R836_Muti_Read(UINT8 *IMR_Result_Data);
R836_ErrCode R836_Section(R836_SectType *SectionArry);
R836_ErrCode R836_F_IMR(R836_SectType *IQ_Pont);
R836_ErrCode R836_IMR_Cross(R836_SectType *IQ_Pont, UINT8 *X_Direct);
R836_ErrCode R836_IMR_Iqcap(R836_SectType *IQ_Point);
R836_ErrCode R836_SetTF(UINT32 u4FreqKHz, UINT8 u1TfType);
R836_ErrCode R836_SetStandard(R836_Standard_Type RT_Standard);
R836_ErrCode R836_SetFrequency(R836_Set_Info R836_INFO);

R836_Sys_Info_Type R836_Sys_Sel(R836_Standard_Type R836_Standard);
R836_Freq_Info_Type R836_Freq_Sel(UINT32 LO_freq, UINT32 RF_freq, R836_Standard_Type R836_Standard);
R836_SysFreq_Info_Type R836_SysFreq_Sel(R836_Standard_Type R836_Standard, UINT32 RF_freq);

UINT8 R836_Filt_Cal_ADC(UINT32 IF_Freq, UINT8 R836_BW, UINT8 FilCal_Gap);


R836_Sys_Info_Type R836_Sys_Sel(R836_Standard_Type R836_Standard) {
    R836_Sys_Info_Type R836_Sys_Info;

    switch (R836_Standard) {

    case R836_DVB_T_6M:
    case R836_DVB_T2_6M:
        R836_Sys_Info.IF_KHz = 4570;                    //IF
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7150;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x05;              //R11[3:0]=5 (2.0M)
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T_7M:
    case R836_DVB_T2_7M:
        R836_Sys_Info.IF_KHz = 4570;                     //IF
        R836_Sys_Info.BW = 0x40;                           //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7750;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x08;              //R11[3:0]=8 (1.45M)
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T_8M:
    case R836_DVB_T2_8M:
        R836_Sys_Info.IF_KHz = 4570;                     //IF
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8130;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x09;              //R11[3:0]=9 (1.15M)
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T2_1_7M:
        R836_Sys_Info.IF_KHz = 1900;
        R836_Sys_Info.BW = 0x40;                           //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7800;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x08;              //R11[3:0]=8
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=0, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0,  lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DVB_T2_10M:
        R836_Sys_Info.IF_KHz = 5600;
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 10800;         //CAL IF
        R836_Sys_Info.HPF_COR = 0x0C;              //R11[3:0]=12
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0,  lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DVB_C_8M:
        R836_Sys_Info.IF_KHz = 5070;
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 9000;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x0A;              //R11[3:0]=10
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x02;   //R30[1:0]=10, lna=max-1 & Buf 4, hpf+1
        break;

    case R836_DVB_C_6M:
        R836_Sys_Info.IF_KHz = 5070;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 8025;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x03;              //R11[3:0]=3
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0,  lna=max-1 & Buf 4, hpf+3
        break;

    case R836_J83B:
        R836_Sys_Info.IF_KHz = 5070;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7850;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x03;              //R11[3:0]=3
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_ISDB_T_4063:
        R836_Sys_Info.IF_KHz = 4063;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7000;          //CAL IF  //7200
        R836_Sys_Info.HPF_COR = 0x08;              //R11[3:0]=8
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_ISDB_T_4570:
        R836_Sys_Info.IF_KHz = 4570;                    //IF
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7250;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x05;              //R11[3:0]=5 (2.0M)
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DTMB_8M_4570:
        R836_Sys_Info.IF_KHz = 4570;
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8330;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x0B;              //R11[3:0]=11
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DTMB_6M_4500:
        R836_Sys_Info.IF_KHz = 4500;
        R836_Sys_Info.BW = 0x40;                           //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7000;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x05;              //R11[3:0]=5
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x02;   //R30[1:0]=10, lna=max-1 & Buf 4, hpf+1
        break;

    case R836_ATSC:
        R836_Sys_Info.IF_KHz = 5070;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7900;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=0, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DVB_T_6M_IF_5M:
    case R836_DVB_T2_6M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;                    //IF
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7700;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4 (2.25M)
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T_7M_IF_5M:
    case R836_DVB_T2_7M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;                     //IF
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8000;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x06;              //R11[3:0]=7 (1.67M)
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T_8M_IF_5M:
    case R836_DVB_T2_8M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;                     //IF
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8500;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x08;              //R11[3:0]=8 (1.45M)
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DVB_T2_1_7M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x60;                           //BW=6M
        R836_Sys_Info.FILT_CAL_IF = 5900;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x01;              //R11[3:0]=1
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=0, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DVB_C_8M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 9000;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x0A;              //R11[3:0]=10
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x02;   //R30[1:0]=10, lna=max-1 & Buf 4, hpf+1
        break;

    case R836_DVB_C_6M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 8100;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_J83B_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7800;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x03;              //R11[3:0]=3
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=1, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_ISDB_T_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7700;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4 (2.25M)
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x03;   //R30[1:0]=11, buf 8, hpf+1
        break;

    case R836_DTMB_8M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8650;   //R836_Sys_Info.FILT_CAL_IF=8650;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x09;              //R11[3:0]=9
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_DTMB_6M_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x40;                           //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7700;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_ATSC_IF_5M:
        R836_Sys_Info.IF_KHz = 5000;
        R836_Sys_Info.BW = 0x40;                          //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7900;          //CAL IF
        R836_Sys_Info.HPF_COR = 0x04;              //R11[3:0]=4
        R836_Sys_Info.FILT_EXT_ENA = 0x00;      //R11[4]=0, ext disable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    case R836_FM:
        R836_Sys_Info.IF_KHz = 2400;
        R836_Sys_Info.BW = 0x40;                           //BW=7M
        R836_Sys_Info.FILT_CAL_IF = 7200;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x02;              //R11[3:0]=2
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    default:  //R836_DVB_T_8M
        R836_Sys_Info.IF_KHz = 4570;                     //IF
        R836_Sys_Info.BW = 0x00;                           //BW=8M
        R836_Sys_Info.FILT_CAL_IF = 8330;           //CAL IF
        R836_Sys_Info.HPF_COR = 0x0A;              //R11[3:0]=10
        R836_Sys_Info.FILT_EXT_ENA = 0x10;      //R11[4]=1, ext enable
        R836_Sys_Info.FILT_EXT_WIDEST = 0x00; //R30[2]=0, ext normal
        R836_Sys_Info.FILT_EXT_POINT = 0x00;   //R30[1:0]=0, lna=max-1 & Buf 4, hpf+3
        break;

    }


    //Set By DTV/ATV
    if (R836_Standard < R836_ATV_SIZE) {  //ATV
        R836_Sys_Info.SWCAP_CLK = 0x02;      //8k       (R18[1:0]=2)
        R836_Sys_Info.NA_PWR_DET = 0x80;    //off         (R30[7]=1)
        R836_Sys_Info.SWBUF_CUR = 0x00;     //high  (R4[2]=0)
        R836_Sys_Info.SD_IM = 0x08;               //2       (R3[3:2]=2'b10)
    } else {  //other DTV
        R836_Sys_Info.SWCAP_CLK = 0x02;      //8k       (R18[1:0]=2) //AGC 500Hz map to 8k
        R836_Sys_Info.NA_PWR_DET = 0x80;   //on         (R30[7]=0)
        R836_Sys_Info.SWBUF_CUR = 0x04;     //low  (R4[2]=1)
        R836_Sys_Info.SD_IM = 0x00;              //0     (R3[3:2]=2'b00)
    }

    R836_Sys_Info.FILT_CUR = 0x00;         //highest  (R10[6:5]=2'b00)
    R836_Sys_Info.RF_BUF_CUR = 0x00;    //high  (R4[7]=0)
    R836_Sys_Info.TF_CUR = 0x40;                  //low       (R3[6]=1)
    R836_Sys_Info.LNA_DET_MODE = 0x01;    //discharge (R31[0]=1)
    R836_Sys_Info.NA_DISCHARGE = 0x04;   //1          (R31[4:2]=3'b001)
    R836_Sys_Info.AGC_CLK = 0x00;              //1k        (R27[5:3]=3'b000)
    R836_Sys_Info.FILT_COMP = 0x20;      //1          (R30[6:5]=2'b01)

    //Filter 3dB
    switch (R836_Standard) {
    case R836_DVB_C_8M_IF_5M:
        R836_Sys_Info.FILT_3DB = 0x08;         // ON       (R30[3]=1)
        break;

    default:
        R836_Sys_Info.FILT_3DB = 0x00;         // OFF      (R30[3]=0)
        break;
    }

    //HPF_notch
    if (R836_Standard == R836_DVB_T2_1_7M_IF_5M) R836_Sys_Info.HPF_NOTCH = 0x10;          //low        (R6[4]=1)
    else R836_Sys_Info.HPF_NOTCH = 0x00;          //high        (R6[4]=0)

    //BW 1.7M
    if ((R836_Standard == R836_DVB_T2_1_7M) || (R836_Standard == R836_FM)) R836_Sys_Info.V17M = 0x80;       //enable, R11[7]=1
    else R836_Sys_Info.V17M = 0x00;       //disable, R11[7]=0, (include DVBT2 1.7M IF=5MHz)

    //TF Type select
    switch (R836_Standard) {

    case R836_DVB_C_8M:
    case R836_DVB_C_6M:
    case R836_J83B:
    case R836_DVB_C_8M_IF_5M:
    case R836_DVB_C_6M_IF_5M:
    case R836_J83B_IF_5M:
        if (R836_DetectTfType[CUR_FE_ID] == R836_UL_USING_BEAD) R836_SetTfType[CUR_FE_ID] = R836_TF_BEAD_LIN_ATSC;   //using bead
        else R836_SetTfType[CUR_FE_ID] = R836_TF_NARROW_ATSC;   //using 270n
        break;

    case R836_ATSC:
    case R836_ATSC_IF_5M:
        if (R836_DetectTfType[CUR_FE_ID] == R836_UL_USING_BEAD) R836_SetTfType[CUR_FE_ID] = R836_TF_BEAD_LIN_ATSC;  //using bead
        else R836_SetTfType[CUR_FE_ID] = R836_TF_NARROW_ATSC;  //using 270n
        break;

    case R836_DTMB_8M_4570:
    case R836_DTMB_6M_4500:
    case R836_DTMB_8M_IF_5M:
    case R836_DTMB_6M_IF_5M:
        if (R836_DetectTfType[CUR_FE_ID] == R836_UL_USING_BEAD) R836_SetTfType[CUR_FE_ID] = R836_TF_BEAD;       //Force using Bead
        else R836_SetTfType[CUR_FE_ID] = R836_TF_NARROW;
        break;

    default:        //DVB-T/T2, ISDB-T
        if (R836_DetectTfType[CUR_FE_ID] == R836_UL_USING_BEAD) R836_SetTfType[CUR_FE_ID] = R836_TF_BEAD_TERR;
        else R836_SetTfType[CUR_FE_ID] = R836_TF_NARROW;
        break;
    }


    return R836_Sys_Info;
}



R836_Freq_Info_Type R836_Freq_Sel(UINT32 LO_freq, UINT32 RF_freq, R836_Standard_Type R836_Standard) {
    R836_Freq_Info_Type R836_Freq_Info;

    //----- RF dependent parameter --------
    //LNA band
    if ((RF_freq >= 0) && (RF_freq < R836_LNA_LOW_LOWEST[R836_SetTfType[CUR_FE_ID]]))  //<164
        R836_Freq_Info.LNA_BAND = 0x60;   //R5[6:5]=2'b11; ultra low
    else if ((RF_freq >= R836_LNA_LOW_LOWEST[R836_SetTfType[CUR_FE_ID]]) && (RF_freq < R836_LNA_MID_LOW[R836_SetTfType[CUR_FE_ID]]))  //164~388
        R836_Freq_Info.LNA_BAND = 0x40;   //R5[6:5]=2'b10; low
    else if ((RF_freq >= R836_LNA_MID_LOW[R836_SetTfType[CUR_FE_ID]]) && (RF_freq < R836_LNA_HIGH_MID[R836_SetTfType[CUR_FE_ID]]))  //388~612
        R836_Freq_Info.LNA_BAND = 0x20;   //R5[6:5]=2'b01; mid
    else     // >612
        R836_Freq_Info.LNA_BAND = 0x00;   //R5[6:5]=2'b00; high

    //----- LO dependent parameter --------
    //IMR point
    if ((LO_freq > 0) && (LO_freq < 133000))  R836_Freq_Info.IMR_MEM = 0;
    else if ((LO_freq >= 133000) && (LO_freq < 221000))  R836_Freq_Info.IMR_MEM = 1;
    else if ((LO_freq >= 221000) && (LO_freq < 450000))  R836_Freq_Info.IMR_MEM = 2;
    else if ((LO_freq >= 450000) && (LO_freq < 789000))  R836_Freq_Info.IMR_MEM = 3;
    else R836_Freq_Info.IMR_MEM = 4;

    //RF polyfilter band
    if ((LO_freq > 0) && (LO_freq < 133000))  R836_Freq_Info.RF_POLY = 0x80;   //R25[7:6]=2'b10; low
    else if ((LO_freq >= 133000) && (LO_freq < 221000))  R836_Freq_Info.RF_POLY = 0x40;   //R25[7:6]=2'b01; mid
    else if ((LO_freq >= 221000) && (LO_freq < 789000))  R836_Freq_Info.RF_POLY = 0x00;   //R25[7:6]=2'b00; highest
    else R836_Freq_Info.RF_POLY = 0xC0;   //R25[7:6]=2'b11; ultra high


    //LPF Cap, Notch
    switch (R836_Standard) {
    case R836_DVB_C_8M:
    case R836_DVB_C_6M:
    case R836_J83B:
    case R836_DVB_C_8M_IF_5M:
    case R836_DVB_C_6M_IF_5M:
    case R836_J83B_IF_5M:
        if ((LO_freq > 0) && (LO_freq < 77000))  {
            R836_Freq_Info.LPF_CAP = 16;
            R836_Freq_Info.LPF_NOTCH = 10;
        } else if ((LO_freq >= 77000) && (LO_freq < 85000)) {
            R836_Freq_Info.LPF_CAP = 16;
            R836_Freq_Info.LPF_NOTCH = 4;
        } else if ((LO_freq >= 85000) && (LO_freq < 115000)) {
            R836_Freq_Info.LPF_CAP = 13;
            R836_Freq_Info.LPF_NOTCH = 3;
        } else if ((LO_freq >= 115000) && (LO_freq < 125000)) {
            R836_Freq_Info.LPF_CAP = 11;
            R836_Freq_Info.LPF_NOTCH = 1;
        } else if ((LO_freq >= 125000) && (LO_freq < 141000)) {
            R836_Freq_Info.LPF_CAP = 9;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 141000) && (LO_freq < 157000)) {
            R836_Freq_Info.LPF_CAP = 8;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 157000) && (LO_freq < 181000)) {
            R836_Freq_Info.LPF_CAP = 6;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 181000) && (LO_freq < 205000)) {
            R836_Freq_Info.LPF_CAP = 3;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else { //LO>=201M
            R836_Freq_Info.LPF_CAP = 0;
            R836_Freq_Info.LPF_NOTCH = 0;
        }

        break;

    default:  //Air, DTMB
        if ((LO_freq > 0) && (LO_freq < 73000))  {
            R836_Freq_Info.LPF_CAP = 8;
            R836_Freq_Info.LPF_NOTCH = 10;
        } else if ((LO_freq >= 73000) && (LO_freq < 81000)) {
            R836_Freq_Info.LPF_CAP = 8;
            R836_Freq_Info.LPF_NOTCH = 4;
        } else if ((LO_freq >= 81000) && (LO_freq < 89000)) {
            R836_Freq_Info.LPF_CAP = 8;
            R836_Freq_Info.LPF_NOTCH = 3;
        } else if ((LO_freq >= 89000) && (LO_freq < 121000)) {
            R836_Freq_Info.LPF_CAP = 6;
            R836_Freq_Info.LPF_NOTCH = 1;
        } else if ((LO_freq >= 121000) && (LO_freq < 145000)) {
            R836_Freq_Info.LPF_CAP = 4;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 145000) && (LO_freq < 153000)) {
            R836_Freq_Info.LPF_CAP = 3;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 153000) && (LO_freq < 177000)) {
            R836_Freq_Info.LPF_CAP = 2;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else if ((LO_freq >= 177000) && (LO_freq < 201000)) {
            R836_Freq_Info.LPF_CAP = 1;
            R836_Freq_Info.LPF_NOTCH = 0;
        } else { //LO>=201M
            R836_Freq_Info.LPF_CAP = 0;
            R836_Freq_Info.LPF_NOTCH = 0;
        }

        break;

    } //end switch(standard)

    return R836_Freq_Info;

}



R836_SysFreq_Info_Type R836_SysFreq_Sel(R836_Standard_Type R836_Standard, UINT32 RF_freq) {
    R836_SysFreq_Info_Type R836_SysFreq_Info;

    switch (R836_Standard) {

    case R836_DVB_T_6M:
    case R836_DVB_T_8M:
    case R836_DVB_T_6M_IF_5M:
    case R836_DVB_T_8M_IF_5M:

        if (R836_Chip == R836_R)
	{
		if((RF_freq>=686000) && (RF_freq<=694000))  //690
		{
            R836_SysFreq_Info.LNA_VTH_L=0xA4;            // LNA VTH/L=1.34/0.74     (R13=0xA4)
            R836_SysFreq_Info.RF_TOP=0xA0;         // RF TOP=2   
			R836_SysFreq_Info.NRB_BW=0x00;         // Nrb BW=widest              
		}
		else
		{
			R836_SysFreq_Info.LNA_VTH_L = 0xA5;	   // LNA VTH/L=1.34/0.84     (R13=0xA5)
			R836_SysFreq_Info.RF_TOP=0x40;         // RF TOP=5   
			R836_SysFreq_Info.NRB_BW=0xC0;         // Nrb BW=lowest           (R27[7:6]=2'b11)	
		}
		    R836_SysFreq_Info.LNA_TOP=0x03;		   // LNA TOP=4               (R27[2:0]=3'b011)
			//R836_SysFreq_Info.LNA_VTH_L=0xA5;	   // LNA VTH/L=1.34/0.84     (R13=0xA5)
            R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0101)
            R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
			//R836_SysFreq_Info.RF_TOP=0x40;       // RF TOP=5                        (R26[7:5]=3'b010)
            R836_SysFreq_Info.NRB_TOP = 0xC0;            // Nrb TOP=3                       (R28[7:4]=4'b1100)
			//R836_SysFreq_Info.NRB_BW=0xC0;       // Nrb BW=lowest                  (R27[7:6]=2'b11)			
			R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        } else {
            if ((RF_freq >= 782000) && (RF_freq <= 790000)) {
                R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L = 0x52;          // LNA VTH/L=0.84/0.54     (R13=0x52)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0101)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x00;               // RF TOP=7                        (R26[7:5]=3'b000)
                R836_SysFreq_Info.NRB_TOP = 0x80;            // Nrb TOP=7                       (R28[7:4]=4'b1000)
                R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                     (R27[7:6]=2'b01)
            } else if((RF_freq>=686000) && (RF_freq<=694000)) //690
			{
                R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L=0xA4;	       // LNA VTH/L=1.34/0.74
				R836_SysFreq_Info.MIXER_TOP=0x05;	       // MIXER TOP=10                 (R28[3:0]=4'b0101)
				R836_SysFreq_Info.MIXER_VTH_L=0x95;        // MIXER VTH/L=1.24/0.84        (R14=0x95)
				R836_SysFreq_Info.RF_TOP=0xA0;             // RF TOP=2                     
				R836_SysFreq_Info.NRB_TOP=0x90;            // Nrb TOP=6                    (R28[7:4]=4'b1001)
				R836_SysFreq_Info.NRB_BW=0x00;             // Nrb BW=widest                (R27[7:6]=2'b00)		
			}
			else
			{
				R836_SysFreq_Info.LNA_TOP=0x03;		       // LNA TOP=4                    (R27[2:0]=3'b011)
				R836_SysFreq_Info.LNA_VTH_L=0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0101)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                R836_SysFreq_Info.NRB_TOP = 0x90;            // Nrb TOP=6                       (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)			
			}
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)

        }
        if ((RF_freq >= 350000) && (RF_freq <= 540000)) {
            R836_SysFreq_Info.LNA_VTH_L = 0xA4;      // LNA VTH/L=1.34/0.74     (R13=0xA4)
        }
        break;

    case R836_DVB_T2_6M:
    case R836_DVB_T2_8M:
    case R836_DVB_T2_1_7M:
    case R836_DVB_T2_10M:
    case R836_DVB_T2_6M_IF_5M:
    case R836_DVB_T2_8M_IF_5M:
    case R836_DVB_T2_1_7M_IF_5M:

        if (R836_Chip == R836_R) {
#if(DTV_LTE_ONE_EQ==R836_TRUE)
            if ((RF_freq >= 782000) && (RF_freq <= 790000)) {
                R836_SysFreq_Info.LNA_VTH_L = 0xB6;      // LNA VTH/L=1.44/0.94     (R13=0xB6)
                R836_SysFreq_Info.NRB_TOP = 0xB0;            // Nrb TOP=4                       (R28[7:4]=4'b1011)
                R836_SysFreq_Info.NRB_TOP_ADDER = 0;    //Nrb Adder: normal
			R836_SysFreq_Info.RF_TOP=0x40;         // RF TOP=5                        (R26[7:5]=3'b010) 
			R836_SysFreq_Info.NRB_BW=0xC0;         // Nrb BW=lowest           
		}
#else
		
		if((RF_freq>=782000) && (RF_freq<=790000)) 
		{
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.NRB_TOP = 0xC0;            // Nrb TOP=3                       (R28[7:4]=4'b1100)
                R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
			R836_SysFreq_Info.RF_TOP=0x40;          // RF TOP=5                       (R26[7:5]=3'b010) 
			R836_SysFreq_Info.NRB_BW=0xC0;          // Nrb BW=lowest           
		}
#endif
		else if((RF_freq>=686000) && (RF_freq<=694000)) //690
		{
			R836_SysFreq_Info.LNA_VTH_L=0xA2;            // LNA VTH/L=1.34/0.54  
			R836_SysFreq_Info.NRB_TOP=0xC0;         // Nrb TOP=3                      (R28[7:4]=4'b1100)
			R836_SysFreq_Info.NRB_TOP_ADDER=2;      // Nrb Adder: +6
			R836_SysFreq_Info.RF_TOP=0xA0;          // RF TOP=2                    
			R836_SysFreq_Info.NRB_BW=0x00;          // Nrb BW=widest           
		}
		else
		{
			R836_SysFreq_Info.LNA_VTH_L=0xA5;	    // LNA VTH/L=1.34/0.84     (R13=0xA5)
            R836_SysFreq_Info.NRB_TOP=0xC0;          // Nrb TOP=3                      (R28[7:4]=4'b1100)
            R836_SysFreq_Info.NRB_TOP_ADDER=2;   // Nrb Adder: +6
			R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010) 
			R836_SysFreq_Info.NRB_BW=0xC0;          // Nrb BW=lowest           
		}
		
		    R836_SysFreq_Info.LNA_TOP=0x03;		    // LNA TOP=4                      (R27[2:0]=3'b011)
            R836_SysFreq_Info.MIXER_TOP=0x05;	    // MIXER TOP=10                   (R28[3:0]=4'b0101)
			R836_SysFreq_Info.MIXER_VTH_L=0x95;     // MIXER VTH/L=1.24/0.84          (R14=0x95)
			//R836_SysFreq_Info.RF_TOP=0x40;        // RF TOP=5                       (R26[7:5]=3'b010)                 
			//R836_SysFreq_Info.NRB_BW=0xC0;        // Nrb BW=lowest                  (R27[7:6]=2'b11)			
			R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
			R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        } else {
            if ((RF_freq >= 782000) && (RF_freq <= 790000)) {
                R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L = 0x52;          // LNA VTH/L=0.84/0.54     (R13=0x52)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0101)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x00;               // RF TOP=7                        (R26[7:5]=3'b000)
                R836_SysFreq_Info.NRB_TOP = 0x80;            // Nrb TOP=7                       (R28[7:4]=4'b1000)
                R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                     (R27[7:6]=2'b01)
            } else if((RF_freq>=686000) && (RF_freq<=694000)) //690
			{
                R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L=0xA2;	       // LNA VTH/L=1.34/0.54
				R836_SysFreq_Info.MIXER_TOP=0x05;	       // MIXER TOP=10                 (R28[3:0]=4'b0101)
				R836_SysFreq_Info.MIXER_VTH_L=0x95;        // MIXER VTH/L=1.24/0.84        (R14=0x95)
				R836_SysFreq_Info.RF_TOP=0xA0;             // RF TOP=2                     
				R836_SysFreq_Info.NRB_TOP=0x90;            // Nrb TOP=6                    (R28[7:4]=4'b1001)
				R836_SysFreq_Info.NRB_BW=0x00;             // Nrb BW=widest                (R27[7:6]=2'b00)		
			}
			else
			{
				R836_SysFreq_Info.LNA_TOP=0x03;		       // LNA TOP=4                    (R27[2:0]=3'b011)
				R836_SysFreq_Info.LNA_VTH_L=0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0101)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                R836_SysFreq_Info.NRB_TOP = 0x90;            // Nrb TOP=6                       (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)			
			}
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)

        }

        if ((RF_freq >= 350000) && (RF_freq <= 540000)) {
            R836_SysFreq_Info.LNA_VTH_L = 0xA4;      // LNA VTH/L=1.34/0.74     (R13=0xA4)
        }
        break;

    case R836_DVB_T_7M:
    case R836_DVB_T_7M_IF_5M:
    case R836_DVB_T2_7M:
    case R836_DVB_T2_7M_IF_5M:
        if (R836_Chip == R836_R) {
#if(R836_DTV_VHF_ACI2_ENHANCE==R836_TRUE)
            R836_SysFreq_Info.LNA_TOP = 0x02;            // LNA TOP=5                    (R27[2:0]=3'b010)
            R836_SysFreq_Info.LNA_VTH_L = 0xB6;      // LNA VTH/L=1.44/0.94     (R13=0xB6)
            R836_SysFreq_Info.MIXER_TOP = 0x04;          // MIXER TOP=11               (R28[3:0]=4'b0100)
            R836_SysFreq_Info.MIXER_VTH_L = 0xB7;   // MIXER VTH/L=1.44/1.04  (R14=0xB7)
            R836_SysFreq_Info.RF_TOP = 0x80;               // RF TOP=3                        (R26[7:5]=3'b100)
            R836_SysFreq_Info.NRB_TOP = 0x30;            // Nrb TOP=12                       (R28[7:4]=4'b0011)
            R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
#else
            R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
            R836_SysFreq_Info.LNA_VTH_L = 0xB6;      // LNA VTH/L=1.44/0.94     (R13=0xB6)
            R836_SysFreq_Info.MIXER_TOP = 0x04;          // MIXER TOP=11               (R28[3:0]=4'b0100)
            R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
            R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
            R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
            R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
#endif
        } else if (R836_Chip == R836) {
#if(R836_DTV_VHF_ACI2_ENHANCE==R836_TRUE)
            R836_SysFreq_Info.LNA_TOP = 0x02;            // LNA TOP=5                    (R27[2:0]=3'b010)
            R836_SysFreq_Info.LNA_VTH_L = 0xB6;      // LNA VTH/L=1.44/0.94     (R13=0xB6)
            R836_SysFreq_Info.MIXER_TOP = 0x04;          // MIXER TOP=11               (R28[3:0]=4'b0100)
            R836_SysFreq_Info.MIXER_VTH_L = 0xB7;   // MIXER VTH/L=1.44/1.04  (R14=0xB7)
            R836_SysFreq_Info.RF_TOP = 0x80;               // RF TOP=3                        (R26[7:5]=3'b100)
            R836_SysFreq_Info.NRB_TOP = 0x00;            // Nrb TOP=15                       (R28[7:4]=4'b0000)
            R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
#else
            R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
            R836_SysFreq_Info.LNA_VTH_L = 0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
            R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
            R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
            R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
            R836_SysFreq_Info.NRB_TOP = 0x90;            // Nrb TOP=6                       (R28[7:4]=4'b1001)
            R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)

            if ((RF_freq >= 164000) && (RF_freq <= 216000)) {
                R836_SysFreq_Info.LNA_VTH_L = 0xB6;       // LNA VTH/L=1.44/0.94     (R13=0xB6)
                R836_SysFreq_Info.NRB_TOP = 0x20;         // Nrb TOP=13                     (R28[7:4]=4'b0010)
                R836_SysFreq_Info.MIXER_TOP = 0x04;       // MIXER TOP=11               (R28[3:0]=4'b0100)
            }
#endif
        }
        break;

    case R836_DVB_C_8M:
    case R836_DVB_C_6M:
    case R836_J83B:
    case R836_DVB_C_8M_IF_5M:
    case R836_DVB_C_6M_IF_5M:
    case R836_J83B_IF_5M:
        if (RF_freq < 165000) {
            R836_SysFreq_Info.LNA_TOP = 0x02;            // LNA TOP=5                    (R27[2:0]=3'b010)
            R836_SysFreq_Info.LNA_VTH_L = 0x94;          // LNA VTH/L=1.24/0.74      (R13=0x94)
            R836_SysFreq_Info.RF_TOP = 0x80;               // RF TOP=3                        (R26[7:5]=3'b100)
            R836_SysFreq_Info.NRB_TOP = 0x90;            // Nrb TOP=6                       (R28[7:4]=4'b1001)
        } else if ((RF_freq >= 165000) && (RF_freq < 350000)) {
            R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
            R836_SysFreq_Info.LNA_VTH_L = 0x94;          // LNA VTH/L=1.24/0.74     (R13=0x94)
            R836_SysFreq_Info.RF_TOP = 0x80;               // RF TOP=3                        (R26[7:5]=3'b100)
            R836_SysFreq_Info.NRB_TOP = 0x90;            // Nrb TOP=6                       (R28[7:4]=4'b1001)
        } else if ((RF_freq >= 350000) && (RF_freq < 540000)) {
            R836_SysFreq_Info.LNA_TOP = 0x04;            // LNA TOP=3                    (R27[2:0]=3'b100)
            R836_SysFreq_Info.LNA_VTH_L = 0x93;          // LNA VTH/L=1.24/0.64     (R13=0x93)
            R836_SysFreq_Info.RF_TOP = 0xA0;               // RF TOP=2                        (R26[7:5]=3'b101)
            R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
        } else {
            R836_SysFreq_Info.LNA_TOP = 0x04;            // LNA TOP=3                    (R27[2:0]=3'b100)
            R836_SysFreq_Info.LNA_VTH_L = 0x83;          // LNA VTH/L=1.14/0.64     (R13=0x83)
            R836_SysFreq_Info.RF_TOP = 0xA0;               // RF TOP=2                        (R26[7:5]=3'b101)
            R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
        }
        R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
        R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
        R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
        R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
        R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
        R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        break;

    case R836_ISDB_T_4063:
    case R836_ISDB_T_4570:
    case R836_ISDB_T_IF_5M:

        if (R836_Chip == R836_R) {
            if ((RF_freq >= 350000) && (RF_freq <= 540000)) {
                R836_SysFreq_Info.LNA_VTH_L = 0xA4;      // LNA VTH/L=1.34/0.74     (R13=0xA4)
            } else {
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
            }
            R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
            R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
            R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
            R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
            R836_SysFreq_Info.NRB_TOP = 0x80;            // Nrb TOP=7                       (R28[7:4]=4'b1000)
            R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x60;    //RF disch=3                         (R31[7:5]=3'b011)
        } else {
            if ((RF_freq >= 690000) && (RF_freq <= 700000)) {
                R836_SysFreq_Info.LNA_TOP = 0x02;            // LNA TOP=5                    (R27[2:0]=3'b010)
                R836_SysFreq_Info.LNA_VTH_L = 0x62;          // LNA VTH/L=0.94/0.54     (R13=0x62)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0xC0;            // Nrb TOP=3                       (R28[7:4]=4'b1100)
                R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                     (R27[7:6]=2'b01)
            } else {
                R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
                R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
            }
            R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
            R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
            R836_SysFreq_Info.RF_DISCHARGE = 0x60;    //RF disch=3                         (R31[7:5]=3'b011)

        }
        break;

    case R836_DTMB_8M_4570:
    case R836_DTMB_6M_4500:
    case R836_DTMB_8M_IF_5M:
    case R836_DTMB_6M_IF_5M:
        R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
        R836_SysFreq_Info.LNA_VTH_L = 0xA5;      // LNA VTH/L=1.34/0.84     (R13=0xA5)
        R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
        R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
        R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
        R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
        R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
        R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
        R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
        R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        break;

    case R836_ATSC:
    case R836_ATSC_IF_5M:
        if (R836_DetectTfType[CUR_FE_ID] == R836_UL_USING_BEAD) {
            if (RF_freq < 88000) {
                R836_SysFreq_Info.LNA_TOP = 0x03;             // LNA TOP=4                    (R27[2:0]=3'b011)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;           // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.RF_TOP = 0xC0;               // RF TOP=1                        (R26[7:5]=3'b110)
                R836_SysFreq_Info.NRB_TOP = 0x30;             // Nrb TOP=12                    (R28[7:4]=4'b0011)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 88000) && (RF_freq < 104000)) {
                R836_SysFreq_Info.LNA_TOP = 0x02;             // LNA TOP=5                    (R27[2:0]=3'b010)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;           // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.RF_TOP = 0xA0;               // RF TOP=2                        (R26[7:5]=3'b101)
                R836_SysFreq_Info.NRB_TOP = 0x30;             // Nrb TOP=12                    (R28[7:4]=4'b0011)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 104000) && (RF_freq < 156000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;           // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x30;             // Nrb TOP=12                    (R28[7:4]=4'b0011)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 156000) && (RF_freq < 464000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;           // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 464000) && (RF_freq < 500000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0xB6;           // LNA VTH/L=1.44/0.94     (R13=0xB6)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 685000) && (RF_freq < 700000)) {
                if (R836_Chip == R836_R) {
                    R836_SysFreq_Info.LNA_TOP = 0x02;             // LNA TOP=5                    (R27[2:0]=3'b010)
                    R836_SysFreq_Info.LNA_VTH_L = 0x93;           // LNA VTH/L=1.24/0.64     (R13=0x93)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x60;    //RF disch=3                         (R31[7:5]=3'b011)
                } else {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x62;           // LNA VTH/L=0.94/0.54     (R13=0x62)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                   (R27[7:6]=2'b01)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=3                         (R31[7:5]=3'b001)
                }
            } else if ((RF_freq >= 795000) && (RF_freq < 805000)) {
                if (R836_Chip == R836)			     				 {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x62;           // LNA VTH/L=0.94/0.54     (R13=0x62)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                   (R27[7:6]=2'b01)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=3                         (R31[7:5]=3'b001)
                }		else {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                    R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
                }
            } else			  {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            }
        } else {  //270n
            if (RF_freq < 88000) {
                R836_SysFreq_Info.LNA_TOP = 0x02;             // LNA TOP=5                    (R27[2:0]=3'b010)
                R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                R836_SysFreq_Info.RF_TOP = 0x80;               // RF TOP=3                        (R26[7:5]=3'b100)
                R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                    (R28[7:4]=4'b1100)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 88000) && (RF_freq < 104000)) {
                R836_SysFreq_Info.LNA_TOP = 0x02;             // LNA TOP=5                    (R27[2:0]=3'b010)
                R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 104000) && (RF_freq < 248000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 248000) && (RF_freq < 464000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0xA5;           // LNA VTH/L=1.34/0.84     (R13=0xA5)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            } else if ((RF_freq >= 464000) && (RF_freq < 500000)) {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0xB6;           // LNA VTH/L=1.44/0.94     (R13=0xB6)
                R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            }	else if ((RF_freq >= 685000) && (RF_freq < 700000)) {
                if (R836_Chip == R836_R) {
                    R836_SysFreq_Info.LNA_TOP = 0x02;             // LNA TOP=5                    (R27[2:0]=3'b010)
                    R836_SysFreq_Info.LNA_VTH_L = 0x93;           // LNA VTH/L=1.24/0.64     (R13=0x93)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x60;    //RF disch=3                         (R31[7:5]=3'b011)
                } else {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x62;           // LNA VTH/L=0.94/0.54     (R13=0x62)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                   (R27[7:6]=2'b01)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=3                         (R31[7:5]=3'b001)
                }
            } else if ((RF_freq >= 795000) && (RF_freq < 805000)) {
                if (R836_Chip == R836)			     				 {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x62;           // LNA VTH/L=0.94/0.54     (R13=0x62)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0xC0;             // Nrb TOP=3                      (R28[7:4]=4'b1100)
                    R836_SysFreq_Info.NRB_BW = 0x40;             // Nrb BW=wide                   (R27[7:6]=2'b01)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=3                         (R31[7:5]=3'b001)
                }		else {
                    R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                    R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                    R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                    R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                    R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                    R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
                }
            } else			  {
                R836_SysFreq_Info.LNA_TOP = 0x01;             // LNA TOP=6                    (R27[2:0]=3'b001)
                R836_SysFreq_Info.LNA_VTH_L = 0x94;           // LNA VTH/L=1.24/0.74     (R13=0x94)
                R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
                R836_SysFreq_Info.NRB_TOP = 0x90;             // Nrb TOP=6                      (R28[7:4]=4'b1001)
                R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
                R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
            }

        }

        R836_SysFreq_Info.MIXER_TOP = 0x04;          // MIXER TOP=11               (R28[3:0]=4'b0100)
        R836_SysFreq_Info.MIXER_VTH_L = 0xB7;   // MIXER VTH/L=1.44/1.04  (R14=0xB7)
        R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
        R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
//			R836_SysFreq_Info.RF_DISCHARGE=0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        break;

    case R836_FM:
        R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
        R836_SysFreq_Info.LNA_VTH_L = 0xA4;      // LNA VTH/L=1.34/0.74     (R13=0xA4)
        R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
        R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
        R836_SysFreq_Info.RF_TOP = 0x60;               // RF TOP=4                        (R26[7:5]=3'b011)
        R836_SysFreq_Info.NRB_TOP = 0x20;            // Nrb TOP=13                       (R28[7:4]=4'b0010)
        R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
        R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
        R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
        R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        break;

    default: //DVB-T 8M
        R836_SysFreq_Info.LNA_TOP = 0x03;            // LNA TOP=4                    (R27[2:0]=3'b011)
        R836_SysFreq_Info.LNA_VTH_L = 0xA4;      // LNA VTH/L=1.34/0.74     (R13=0xA4)
        R836_SysFreq_Info.MIXER_TOP = 0x05;          // MIXER TOP=10               (R28[3:0]=4'b0100)
        R836_SysFreq_Info.MIXER_VTH_L = 0x95;   // MIXER VTH/L=1.24/0.84  (R14=0x95)
        R836_SysFreq_Info.RF_TOP = 0x40;               // RF TOP=5                        (R26[7:5]=3'b010)
        R836_SysFreq_Info.NRB_TOP = 0xC0;            // Nrb TOP=3                       (R28[7:4]=4'b1100)
        R836_SysFreq_Info.NRB_BW = 0xC0;             // Nrb BW=lowest                  (R27[7:6]=2'b11)
        R836_SysFreq_Info.LNA_DISCHARGE = 0x0A; //LNA disch=10                   (R5[4:0]=5'b01010)
        R836_SysFreq_Info.NRB_TOP_ADDER = 2;      //Nrb Adder: +6
        R836_SysFreq_Info.RF_DISCHARGE = 0x20;    //RF disch=1                         (R31[7:5]=3'b001)
        break;

    } //end switch


    //TF LPF setting
    switch (R836_Standard) {
    case R836_DTMB_8M_4570:
    case R836_DTMB_6M_4500:
    case R836_DTMB_8M_IF_5M:
    case R836_DTMB_6M_IF_5M:
        if (RF_freq <= 196000) R836_SysFreq_Info.BYP_LPF = 0x04;      //low pass  (R1[2]=1)
        else R836_SysFreq_Info.BYP_LPF = 0x00;      //bypass  (R1[2]=0)

        break;

    default:  //other standard
        if (RF_freq <= 236000) R836_SysFreq_Info.BYP_LPF = 0x04;      //low pass  (R1[2]=1)
        else R836_SysFreq_Info.BYP_LPF = 0x00;      //bypass  (R1[2]=0)

        break;
    } //end switch

    return R836_SysFreq_Info;

}

R836_ErrCode R836_Init(void) {
    UINT8 i;

    if (R836_Initial_done_flag[CUR_FE_ID] == R836_FALSE) {
        //reset filter cal. data
        for (i = 0; i < R836_STD_SIZE; i++) {
            R836_Fil_Cal_flag[CUR_FE_ID][i] = R836_FALSE;
            R836_Fil_Cal_code[CUR_FE_ID][i] = 0;
            R836_Fil_Cal_BW[CUR_FE_ID][i] = 0x00;
            R836_Fil_Cal_LpfLsb[CUR_FE_ID][i] = 0;
        }

        if (R836_IMR_done_flag[CUR_FE_ID] == R836_FALSE) {
            //do UL TF check
            if (R836_InitReg() != R836_RT_Success)        return R836_RT_Fail;

            if (R836_TF_Check() != R836_RT_Success)        return R836_RT_Fail;

            //start IMR calibration
            if (R836_InitReg() != R836_RT_Success)        //write initial reg before doing IMR Cal
                return R836_RT_Fail;

            if (R836_Cal_Prepare(R836_IMR_CAL) != R836_RT_Success)     return R836_RT_Fail;

            if (R836_IMR(3, R836_TRUE) != R836_RT_Success)       //Full K node 3
                return R836_RT_Fail;

            if (R836_IMR(0, R836_FALSE) != R836_RT_Success) return R836_RT_Fail;

            if (R836_IMR(1, R836_FALSE) != R836_RT_Success) return R836_RT_Fail;

            if (R836_IMR(2, R836_FALSE) != R836_RT_Success) return R836_RT_Fail;

            if (R836_IMR(4, R836_TRUE) != R836_RT_Success)   //Full K node 4
                return R836_RT_Fail;

            R836_IMR_done_flag[CUR_FE_ID] = R836_TRUE;
        }

        //do Xtal check
#if(R836_SHARE_XTAL_OUT==R836_TRUE)
        R836_Xtal_Pwr[CUR_FE_ID] = R836_XTAL_GM3V_STRONG;
#else
        if (R836_InitReg() != R836_RT_Success)        return R836_RT_Fail;

        if (R836_Xtal_Check() != R836_RT_Success)        return R836_RT_Fail;

        if (R836_Xtal_Pwr_tmp[CUR_FE_ID] == R836_XTAL_GM3V_STRONG) R836_Xtal_Pwr[CUR_FE_ID] = R836_XTAL_GM3V_STRONG;
        else R836_Xtal_Pwr[CUR_FE_ID] = R836_Xtal_Pwr_tmp[CUR_FE_ID] + 1;
#endif

        R836_Initial_done_flag[CUR_FE_ID] = R836_TRUE;

    } //end if(check init flag)

    //write initial reg
    if (R836_InitReg() != R836_RT_Success)        return R836_RT_Fail;

    R836_pre_standard[CUR_FE_ID] = R836_STD_SIZE;

    return R836_RT_Success;
}



R836_ErrCode R836_InitReg(void) {
    UINT8 InitArrayCunt = 0;

    //Write Full Table, Set Xtal Power = highest at initial
    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = R836_REG_NUM;
    for (InitArrayCunt = 0; InitArrayCunt < R836_REG_NUM; InitArrayCunt++) {
        R836_I2C_Len[CUR_FE_ID].Data[InitArrayCunt] = R836_iniArray[InitArrayCunt];
        R836_Array[CUR_FE_ID][InitArrayCunt] = R836_iniArray[InitArrayCunt];
    }
    if (R836_I2C_Write_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}


R836_ErrCode R836_TF_Check(void) {
    UINT32   RingVCO = 0;
    UINT32   RingFreq = 72000;
    UINT32   RingRef = R836_Xtal;
    UINT8     divnum_ring = 0;
    UINT8   VGA_Count = 0;
    UINT8   VGA_Read = 0;

	R836_Delay_MS(10);

    //check status
    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = 4;
    if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
        R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
    }

    if ((R836_I2C_Len[CUR_FE_ID].Data[3] & 0xE0) == 0x60) R836_Chip = R836;
    else if ((R836_I2C_Len[CUR_FE_ID].Data[3] & 0xE0) == 0x40) R836_Chip = R836_R;
    else R836_Chip = R836;

    if (R836_Xtal == 16000)  //16M
        divnum_ring = 11;
    else if (R836_Xtal == 24000) //24M
        divnum_ring = 2;
    else if (R836_Xtal == 27000) //27M
        divnum_ring = 0;
    else divnum_ring = 11;

    RingVCO = (16 + divnum_ring) * 8 * RingRef;
    RingFreq = RingVCO / 48;

    if (R836_Cal_Prepare(R836_TF_LNA_CAL) != R836_RT_Success)      return R836_RT_Fail;

    //Set Ring PLL, (R24, R25)
    R836_I2C[CUR_FE_ID].RegAddr = 0x18;
    R836_Array[CUR_FE_ID][24] = (R836_Array[CUR_FE_ID][24] & 0x00) | 0x80 | divnum_ring;    //pre div=6 & div_num
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0x00) | 0x8B;  //out div=8, RF poly=low band, power=min_lp
    if (RingVCO >= 3200000) R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0xDF);   //vco_band=high, R25[5]=0
    else R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] | 0x20);      //vco_band=low, R25[5]=1

    R836_I2C[CUR_FE_ID].RegAddr = 0x19;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][25];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Must do before PLL()
    if (R836_MUX(RingFreq + 5000, RingFreq, R836_STD_SIZE) != R836_RT_Success)     //FilCal MUX (LO_Freq, RF_Freq)
        return R836_RT_Fail;

    //Set PLL
    if (R836_PLL((RingFreq + 5000), R836_STD_SIZE) != R836_RT_Success)   //FilCal PLL
        return R836_RT_Fail;

    //-----below must set after R836_MUX()-------//
    //Set LNA TF=(1,15), Qctrl=off for VGA training
    R836_I2C[CUR_FE_ID].RegAddr = 0x00;
    R836_Array[CUR_FE_ID][0] = 0x1F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // FilterComp OFF
    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
    R836_Array[CUR_FE_ID][15] = R836_Array[CUR_FE_ID][15] & 0xFB;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Byp-LPF: Bypass
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = R836_Array[CUR_FE_ID][1] & 0xFB;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Adc=on; Vga code mode, Gain = -12dB
    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0x00) | 0x10;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // vcomp = 0
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x9F);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //------- increase VGA power to let ADC read value significant ---------//
    for (VGA_Count = 0; VGA_Count < 16; VGA_Count++) {
        R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
        R836_I2C[CUR_FE_ID].Data = (R836_Array[CUR_FE_ID][12] & 0xF0) + VGA_Count;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(R836_VGA_DELAY); //

        if (R836_Muti_Read(&VGA_Read) != R836_RT_Success) return R836_RT_Fail;

        if (VGA_Read > 40 * R836_ADC_READ_COUNT) break;
    }

    //Set LNA TF=(0,0)
    R836_I2C[CUR_FE_ID].RegAddr = 0x00;
    R836_Array[CUR_FE_ID][0] = 0x00;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_Delay_MS(10); //

    if (R836_Muti_Read(&VGA_Read) != R836_RT_Success) return R836_RT_Fail;

    if (VGA_Read > (36 * R836_ADC_READ_COUNT)) R836_DetectTfType[CUR_FE_ID] = R836_UL_USING_BEAD;
    else R836_DetectTfType[CUR_FE_ID] = R836_UL_USING_270NH;

    return R836_RT_Success;
}

R836_ErrCode R836_Xtal_Check(void) {
    UINT8 i = 0;

    // TF force sharp mode (for stable read)
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = R836_Array[CUR_FE_ID][1] | 0x01;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // NA det off (for stable read)
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = R836_Array[CUR_FE_ID][30] | 0x80;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Xtal_pow1=low
    R836_I2C[CUR_FE_ID].RegAddr = 0x10;
    R836_Array[CUR_FE_ID][16] = (R836_Array[CUR_FE_ID][16] | 0x10);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Xtal_pow0=highest
    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
    R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x9F);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set pll autotune = 128kHz
    R836_I2C[CUR_FE_ID].RegAddr = 0x1D;
    R836_Array[CUR_FE_ID][29] = R836_Array[CUR_FE_ID][29] & 0x3F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][29];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set manual initial reg = 1 000000; b5=0 => cap 30p;
    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_Array[CUR_FE_ID][19] = (R836_Array[CUR_FE_ID][19] & 0x80) | 0x40;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set auto
    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_Array[CUR_FE_ID][19] = (R836_Array[CUR_FE_ID][19] & 0xBF);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    for (i = 0; i < R836_XTAL_CHECK_SIZE; i++) {
        if (i == R836_XTAL_GM3V_STRONG) {  //
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x9F) | 0x00;  //highest
            R836_Array[CUR_FE_ID][16] =  R836_Array[CUR_FE_ID][16] | 0x10;  //low
        } else {
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x9F) | ((UINT8)(R836_XTAL_NOR_HIGHEST - i) << 5);
            R836_Array[CUR_FE_ID][16] =  R836_Array[CUR_FE_ID][16] & 0xEF;  //high
        }

        R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x10;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(20);

        R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
        R836_I2C_Len[CUR_FE_ID].Len = 3;
        if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
            if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
        }

        //depend on init Nint & Div value (N=59.6667, Div=16)
        //lock to VCO band 8 if VCO=1845M for 16M Xtal
        //lock to VCO band 46 if VCO=2768M for 24M Xtal
        //lock to VCO band 53 if VCO=2919M for 27M Xtal
#if(R836_Xtal==16000)
        if (((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x40) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) <= 14) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) >= 2))
#elif (R836_Xtal==24000)
        if (((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x40) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) <= 51) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) >= 39))
#elif (R836_Xtal==27000)
        if (((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x40) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) <= 59) && ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x3F) >= 47))
#endif
            {
                R836_Xtal_Pwr_tmp[CUR_FE_ID] = i;
                break;
            }

    if (i == (R836_XTAL_CHECK_SIZE - 1)) {
        R836_Xtal_Pwr_tmp[CUR_FE_ID] = i;
    }
}


return R836_RT_Success;
}

R836_ErrCode R836_Cal_Prepare(UINT8 u1CalFlag) {
    R836_Cal_Info_Type  Cal_Info;

    switch (u1CalFlag) {
    case R836_IMR_CAL:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x60;               //from RF_Buf ON, RF_Buf pwr off
        Cal_Info.LNA_POWER = 0x80;              //LNA power OFF, TF cal OFF, -6dB	OFF
        Cal_Info.MIXER_AMP_GAIN = 0x08;    //manual +8
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x9F;                 //manual: max
        R836_IMR_Cal_Type[CUR_FE_ID] = R836_IMR_CAL;
        break;
    case R836_IMR_LNA_CAL:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x00;              //from RF_Buf ON, RF_Buf pwr on
        Cal_Info.LNA_POWER = 0xE0;             // LNA power OFF, TF cal ON, -6dB ON
        Cal_Info.MIXER_AMP_GAIN = 0x00;    //manual min(0)
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x9F;                 //manual: max
        R836_IMR_Cal_Type[CUR_FE_ID] = R836_IMR_LNA_CAL;
        break;
    case R836_TF_CAL: //TBD
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x60;               //from RF_Buf ON, RF_Buf pwr off
        Cal_Info.LNA_POWER = 0x80;              //LNA power OFF, TF cal OFF, -6dB OFF
        Cal_Info.MIXER_AMP_GAIN = 0x00;    //manual min(0)
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x9F;                  //manual: max
        break;
    case R836_TF_LNA_CAL:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x00;              //from RF_Buf ON, RF_Buf pwr on
        Cal_Info.LNA_POWER = 0xE0;              //LNA power OFF, TF cal ON, -6dB ON
        Cal_Info.MIXER_AMP_GAIN = 0x00;    //manual min(0)
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x80;                  //manual: min(0)
        break;
    case R836_LPF_CAL:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x60;               //from RF_Buf ON, RF_Buf pwr off
        Cal_Info.LNA_POWER = 0x80;              //LNA power OFF, TF cal OFF, -6dB OFF
        Cal_Info.MIXER_AMP_GAIN = 0x08;    //manual +8
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x9F;                 //manual: max
        R836_IMR_Cal_Type[CUR_FE_ID] = R836_LPF_CAL;
        break;
    case R836_LPF_LNA_CAL:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x00;               //from RF_Buf ON, RF_Buf pwr on
        Cal_Info.LNA_POWER = 0xA0;              //LNA power OFF, TF cal ON, -6dB OFF
        Cal_Info.MIXER_AMP_GAIN = 0x00;    //manual min(0)
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x80;                  //manual: min
        break;
    default:
        Cal_Info.FILTER_6DB = 0x08;              //+6dB
        Cal_Info.RFBUF_OUT = 0x60;               //from RF_Buf ON, RF_Buf pwr off
        Cal_Info.LNA_POWER = 0x80;              //LNA power OFF, TF cal OFF, -6dB OFF
        Cal_Info.MIXER_AMP_GAIN = 0x08;    //manual +8
        Cal_Info.MIXER_BUFFER_GAIN = 0x10; //manual min(0)
        Cal_Info.LNA_GAIN = 0x9F;                 //manual: max
    }

    //Ring From RF_Buf Output & RF_Buf Power
    R836_I2C[CUR_FE_ID].RegAddr = 0x04;
    R836_Array[CUR_FE_ID][4] = (R836_Array[CUR_FE_ID][4] & 0xDF) | Cal_Info.RFBUF_OUT;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][4];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //TF cal (LNA power ON/OFF , TF cal ON/OFF, TF_-6dB ON/OFF)
    R836_I2C[CUR_FE_ID].RegAddr = 0x06;
    R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] & 0x1F) | Cal_Info.LNA_POWER;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LNA gain
    R836_I2C[CUR_FE_ID].RegAddr = 0x05;
    R836_Array[CUR_FE_ID][5] = (R836_Array[CUR_FE_ID][5] & 0x60) | Cal_Info.LNA_GAIN;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Mixer Amp Gain
    R836_I2C[CUR_FE_ID].RegAddr = 0x07;
    R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0xE0) | Cal_Info.MIXER_AMP_GAIN;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Mixer Buffer Gain
    R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
    R836_Array[CUR_FE_ID][26] = (R836_Array[CUR_FE_ID][26] & 0xE0) | Cal_Info.MIXER_BUFFER_GAIN;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set filter +0/6dB; NA det=OFF
    R836_I2C[CUR_FE_ID].RegAddr  = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) | Cal_Info.FILTER_6DB | 0x80;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //---- General calibration setting ----//
    //IMR IQ cap=0
    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0xFC);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set RF_Flag ON(%)
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = R836_Array[CUR_FE_ID][1] | 0x01;  //force far-end mode
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //RingPLL power ON
    R836_I2C[CUR_FE_ID].RegAddr = 0x18;
    R836_Array[CUR_FE_ID][24] = (R836_Array[CUR_FE_ID][24] & 0xEF);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LPF filter code = 15
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | 0x0F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //HPF corner=narrowest; LPF coarse=6M; 1.7M disable
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x00) | 0x60;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //ADC/VGA PWR on; Vga code mode(b4=1), Gain = 26.5dB; Large Code mode Gain(b5=1)
    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0x00) | 0x3B;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LNA, RF, Nrb dector pw on; det2 cap=IF_det
    R836_I2C[CUR_FE_ID].RegAddr = 0x1D;
    R836_Array[CUR_FE_ID][29] = (R836_Array[CUR_FE_ID][29] & 0xF0) | 0x02;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][29];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}




R836_ErrCode R836_IMR(UINT8 IMR_MEM, BOOL IM_Flag) {
    UINT32 RingVCO = 0;
    UINT32 RingFreq = 0;
    UINT8  u1MixerGain = 8;
    UINT32 RingRef = R836_Xtal;
    UINT8   divnum_ring = 0;

    R836_SectType IMR_POINT;

    R836_Array[CUR_FE_ID][24] &= 0x3F;    //clear ring_div1, R24[7:6]
    R836_Array[CUR_FE_ID][25] &= 0xFC;   //clear ring_div2, R25[1:0]

    if (R836_Xtal == 16000)  //16M
        divnum_ring = 9;
    else if (R836_Xtal == 24000) //24M
        divnum_ring = 1;
    else if (R836_Xtal == 27000) //27M
        divnum_ring = 0;
    else divnum_ring = 9;

    RingVCO = (16 + divnum_ring) * 8 * RingRef;

    if (RingVCO >= 3200000) R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0xDF);   //vco_band=high, R25[5]=0
    else R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] | 0x20);      //vco_band=low, R25[5]=1

    switch (IMR_MEM) {
    case 0: // RingFreq = 66.66M
        RingFreq = RingVCO / 48;
        R836_Array[CUR_FE_ID][24] |= 0x80;  // ring_div1 /6 (2)
        R836_Array[CUR_FE_ID][25] |= 0x03;  // ring_div2 /8 (3)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;  // ring_div_num = 9 for 16MHz RingRef
        u1MixerGain = 8;
        break;
    case 1: // RingFreq = 200M
        RingFreq = RingVCO / 16;
        R836_Array[CUR_FE_ID][24] |= 0x00;  // ring_div1 /4 (0)
        R836_Array[CUR_FE_ID][25] |= 0x02;  // ring_div2 /4 (2)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;
        u1MixerGain = 6;
        break;
    case 2: // RingFreq = 400M
        RingFreq = RingVCO / 8;
        R836_Array[CUR_FE_ID][24] |= 0x00;  // ring_div1 /4 (0)
        R836_Array[CUR_FE_ID][25] |= 0x01;  // ring_div2 /2 (1)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;
        u1MixerGain = 6;
        break;
    case 3: // RingFreq = 533.33M
        RingFreq = RingVCO / 6;
        R836_Array[CUR_FE_ID][24] |= 0x80;  // ring_div1 /6 (2)
        R836_Array[CUR_FE_ID][25] |= 0x00;  // ring_div2 /1 (0)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;
        u1MixerGain = 8;
        break;
    case 4: // RingFreq = 800M
        RingFreq = RingVCO / 4;
        R836_Array[CUR_FE_ID][24] |= 0x00;  // ring_div1 /4 (0)
        R836_Array[CUR_FE_ID][25] |= 0x00;  // ring_div2 /1 (0)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;
        u1MixerGain = 8;
        break;
    default:
        RingFreq = RingVCO / 4;
        R836_Array[CUR_FE_ID][24] |= 0x00;  // ring_div1 /4 (0)
        R836_Array[CUR_FE_ID][25] |= 0x00;  // ring_div2 /1 (0)
        //R836_Array[CUR_FE_ID][25] |= 0x00;  // vco_band = 0 (high)
        //R836_Array[CUR_FE_ID][24] |= divnum_ring;
        u1MixerGain = 8;
        break;
    }

    //Mixer Amp Gain
    R836_I2C[CUR_FE_ID].RegAddr = 0x07;
    R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0xE0) | u1MixerGain;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //write I2C to set RingPLL
    R836_I2C[CUR_FE_ID].RegAddr = 0x18;
    R836_Array[CUR_FE_ID][24] = (R836_Array[CUR_FE_ID][24] & 0xF0) | divnum_ring;   //ring_div_num, R24[3:0]
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x19;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][25];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Ring PLL power
    if ((RingFreq > 0) && (RingFreq < R836_RING_POWER_FREQ))  R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0xF3) | 0x08;   //R25[3:2]=2'b10; min_lp
    else R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0xF3) | 0x00;   //R25[3:2]=2'b00; min

    R836_I2C[CUR_FE_ID].RegAddr = 0x19;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][25];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Must do MUX before PLL()
    if (R836_MUX(RingFreq - R836_IMR_IF, RingFreq, R836_STD_SIZE) != R836_RT_Success)      //IMR MUX (LO, RF)
        return R836_RT_Fail;

    if (R836_PLL((RingFreq - R836_IMR_IF), R836_STD_SIZE) != R836_RT_Success)  //IMR PLL
        return R836_RT_Fail;

    //Set TF, place after R836_MUX( )
    //TF is dependent to LNA/Mixer Gain setting
    if (R836_SetTF(RingFreq, (UINT8)R836_SetTfType[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //clear IQ_cap
    IMR_POINT.Iqcap = R836_Array[CUR_FE_ID][3] & 0xFC;

    if (IM_Flag == R836_TRUE) {
        if (R836_IQ(&IMR_POINT) != R836_RT_Success) return R836_RT_Fail;
    } else {
        IMR_POINT.Gain_X = R836_IMR_Data[CUR_FE_ID][3].Gain_X;
        IMR_POINT.Phase_Y = R836_IMR_Data[CUR_FE_ID][3].Phase_Y;
        IMR_POINT.Value = R836_IMR_Data[CUR_FE_ID][3].Value;
        //IMR_POINT.Iqcap = R836_IMR_Data[CUR_FE_ID][3].Iqcap;
        if (R836_F_IMR(&IMR_POINT) != R836_RT_Success) return R836_RT_Fail;
    }

    //Save IMR Value
    switch (IMR_MEM) {
    case 0:
        R836_IMR_Data[CUR_FE_ID][0].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][0].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][0].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][0].Iqcap = IMR_POINT.Iqcap;
        break;
    case 1:
        R836_IMR_Data[CUR_FE_ID][1].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][1].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][1].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][1].Iqcap = IMR_POINT.Iqcap;
        break;
    case 2:
        R836_IMR_Data[CUR_FE_ID][2].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][2].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][2].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][2].Iqcap = IMR_POINT.Iqcap;
        break;
    case 3:
        R836_IMR_Data[CUR_FE_ID][3].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][3].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][3].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][3].Iqcap = IMR_POINT.Iqcap;
        break;
    case 4:
        R836_IMR_Data[CUR_FE_ID][4].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][4].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][4].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][4].Iqcap = IMR_POINT.Iqcap;
        break;
    default:
        R836_IMR_Data[CUR_FE_ID][4].Gain_X  = IMR_POINT.Gain_X;
        R836_IMR_Data[CUR_FE_ID][4].Phase_Y = IMR_POINT.Phase_Y;
        R836_IMR_Data[CUR_FE_ID][4].Value = IMR_POINT.Value;
        R836_IMR_Data[CUR_FE_ID][4].Iqcap = IMR_POINT.Iqcap;
        break;
    }
    return R836_RT_Success;
}


R836_ErrCode R836_PLL(UINT32 LO_Freq, R836_Standard_Type R836_Standard) {
    UINT8  MixDiv = 2;
    UINT8  DivBuf = 0;
    UINT8  Ni = 0;
    UINT8  Si = 0;
    UINT8  DivNum = 0;
    UINT8  Nint = 0;
    UINT32 VCO_Min = 1730000;
    UINT32 VCO_Max = VCO_Min * 2;
    UINT32 VCO_Freq = 0;
    UINT32 PLL_Ref	= R836_Xtal;
    UINT32 VCO_Fra	= 0;
    UINT16 Nsdm = 2;
    UINT16 SDM = 0;
    UINT16 SDM16to9 = 0;
    UINT16 SDM8to1 = 0;
    UINT8   CP_CUR = 0x00;
    UINT8   CP_OFFSET = 0x00;
    UINT8   SDM_RES = 0x00;
    UINT8   XTAL_POW1 = 0x00;
    UINT8   XTAL_POW0 = 0x00;
    //UINT8   XTAL_GM = 0x00;
    UINT16 u2XalDivJudge;
    UINT8   u1XtalDivRemain;
    UINT8   VCO_current_trial = 0;
    UINT8   u1RfFlag = 0;
    UINT8   u1PulseFlag = 0;
    UINT8   CP_I2 = 0x00;
    UINT8   NS_RES = 0x00;

    //TF, NA fix
    u1RfFlag = (R836_Array[CUR_FE_ID][1] & 0x01);         //R1[0]
    u1PulseFlag = (R836_Array[CUR_FE_ID][30] & 0x80);   //R30[7]

    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = R836_Array[CUR_FE_ID][1] | 0x01;     // TF force sharp mode
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = R836_Array[CUR_FE_ID][30] | 0x80;  // NA det off
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //cp cur & offset setting
    if (R836_Standard < R836_ATV_SIZE) { //ATV
        //current
        if (LO_Freq < (48000 + R836_IF_HIGH)) CP_CUR = 0x10;        //0.5m, [5:3]=010
        else if (LO_Freq < (64000 + R836_IF_HIGH)) CP_CUR = 0x10;        //0.5m, [5:3]=010
        else if (LO_Freq < (80000 + R836_IF_HIGH)) CP_CUR = 0x20;        //0.3m, [5:3]=100
        else if (LO_Freq < (96000 + R836_IF_HIGH)) CP_CUR = 0x28;        //0.2m, [5:3]=101
        else if (LO_Freq < (112000 + R836_IF_HIGH)) CP_CUR = 0x28;        //0.2m, [5:3]=101
        else if (LO_Freq < (128000 + R836_IF_HIGH)) CP_CUR = 0x20;        //0.3m, [5:3]=100
        else if (LO_Freq < (176000 + R836_IF_HIGH)) CP_CUR = 0x18;        //0.4m, [5:3]=011
        else if (LO_Freq < (432000 + R836_IF_HIGH)) CP_CUR = 0x20;        //0.3m, [5:3]=100
        else if (LO_Freq < (592000 + R836_IF_HIGH)) CP_CUR = 0x28;        //0.2m, [5:3]=101
        else if (LO_Freq < (744000 + R836_IF_HIGH)) CP_CUR = 0x20;        //0.3m, [5:3]=100
        else if (LO_Freq < (752000 + R836_IF_HIGH)) CP_CUR = 0x20;        //0.3m, [5:3]=100
        else CP_CUR = 0x20;        //0.3m, [5:3]=100

        //CP_i2
        if (LO_Freq < (48000 + R836_IF_HIGH)) CP_I2 = 0x04;            //x2
        else if (LO_Freq < (64000 + R836_IF_HIGH)) CP_I2 = 0x00;
        else if (LO_Freq < (96000 + R836_IF_HIGH)) CP_I2 = 0x04;           //x2
        else CP_I2 = 0x00;

        //offset
        if (LO_Freq < (88000 + R836_IF_HIGH)) CP_OFFSET = 0x04;  //30u,   [2]=1
        else if (LO_Freq < (96000 + R836_IF_HIGH)) CP_OFFSET = 0x00;  //0u,     [2]=0
        else if (LO_Freq < (160000 + R836_IF_HIGH)) CP_OFFSET = 0x04;  //30u,   [2]=1
        else if ((LO_Freq < (240000 + R836_IF_HIGH)) && (LO_Freq > (232000 + R836_IF_HIGH))) CP_OFFSET = 0x04;  //30u,   [2]=1
        else if ((LO_Freq < (272000 + R836_IF_HIGH)) && (LO_Freq > (264000 + R836_IF_HIGH))) CP_OFFSET = 0x04;  //30u,   [2]=1
        else CP_OFFSET = 0x00;  //0u,     [2]=0

        if ((LO_Freq < (64000 + R836_IF_HIGH)) && (LO_Freq > (48000 + R836_IF_HIGH))) NS_RES = 0x02;        //100R
        else NS_RES = 0x00;        //short
    } else {  //DTV
        if (LO_Freq < (96000 + R836_IF_HIGH))	        CP_CUR = 0x28;        //0.2m, [5:3]=101
        else CP_CUR = 0x00;        //0.7m, [5:3]=000

        if ((LO_Freq < (80000 + R836_IF_HIGH)) && (LO_Freq > (72000 + R836_IF_HIGH))) CP_OFFSET = 0x04;  //30u,   [2]=1
        else CP_OFFSET = 0x00;  //0u,     [2]=0

        CP_I2 = 0x00;
        NS_RES = 0x00;        //short
    }

    //CP ix2 & Ns_RES
    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_Array[CUR_FE_ID][19] = (R836_Array[CUR_FE_ID][19] & 0xF9) | CP_I2 | NS_RES;  // CP_i2:b2, Ns_RES: b1
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //CP current & Div Cuurent:100uA(10)
    R836_I2C[CUR_FE_ID].RegAddr = 0x11;
    R836_Array[CUR_FE_ID][17] = (R836_Array[CUR_FE_ID][17] & 0xC4) | 0x02 | CP_CUR;  // [5:3]=CP_CUR, [1:0]=2'b10
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][17];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // VCO current = 3(011) & CP Offset
    R836_I2C[CUR_FE_ID].RegAddr = 0x12;
    R836_Array[CUR_FE_ID][18] = (R836_Array[CUR_FE_ID][18] & 0x1B) | 0x60 | CP_OFFSET; // [7:5]=3'b011, [2]=offset
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][18];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set XTAL Power
#if(R836_SHARE_XTAL_OUT==R836_TRUE)
    XTAL_POW1 = 0x10;        //low,       R16[4]=1
    XTAL_POW0 = 0x00;        //highest,   R15[6:5]=00

    //R836_SetXtalIntCap(XTAL_CAP_SMALL);
#else
    if (R836_Initial_done_flag[CUR_FE_ID] == R836_TRUE) {

        if (R836_Xtal_Pwr[CUR_FE_ID] < R836_XTAL_NOR_HIGH) {
            XTAL_POW1 = 0x00;        //high,       R16[4]=0
            XTAL_POW0 = 0x20;        //high,       R15[6:5]=01
        } else if (R836_Xtal_Pwr[CUR_FE_ID] <= R836_XTAL_NOR_HIGHEST) {
            XTAL_POW1 = 0x00;        //high,       R16[4]=0
            XTAL_POW0 = ((UINT8)(R836_XTAL_NOR_HIGHEST - R836_Xtal_Pwr[CUR_FE_ID]) << 5);
        } else {
            XTAL_POW1 = 0x10;        //low,       R16[4]=1
            XTAL_POW0 = 0x00;        //highest,   R15[6:5]=00
        }

    } else {
        XTAL_POW1 = 0x10;        //low,       R16[4]=1
        XTAL_POW0 = 0x00;        //highest,   R15[6:5]=00
    }
#endif
    //set POW1 first to prevent dramatical swing drop when Inti_Reg(low/highest) then SetPllData
    R836_I2C[CUR_FE_ID].RegAddr = 0x10;
    R836_Array[CUR_FE_ID][16] = (R836_Array[CUR_FE_ID][16] & 0xEF) | XTAL_POW1;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
    R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x9F) | XTAL_POW0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //IQ gen ON & current:Dmin, Bmin(00)
    R836_I2C[CUR_FE_ID].RegAddr = 0x17;
    R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] & 0xF8) | 0x00; // [2:1]=2'b00, [0]=1'b0
    R836_I2C[CUR_FE_ID].Data    = R836_Array[CUR_FE_ID][23];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set pll autotune = 62.5kHz (fast)
    R836_I2C[CUR_FE_ID].RegAddr = 0x1D;
    R836_Array[CUR_FE_ID][29] = R836_Array[CUR_FE_ID][29] & 0x3F;
    R836_I2C[CUR_FE_ID].Data    = R836_Array[CUR_FE_ID][29];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Divider
    while (MixDiv <= 64) {
        if (((LO_Freq * MixDiv) >= VCO_Min) && ((LO_Freq * MixDiv) < VCO_Max)) {
            DivBuf = MixDiv;
            while (DivBuf > 2) {
                DivBuf = DivBuf >> 1;
                DivNum++;
            }
            break;
        }
        MixDiv = MixDiv << 1;
    }

    //SDM_Res
    if (MixDiv <= 4) {  //Div=2,4
        SDM_RES = 0x00;    //short, R19[4:3]=00
    } else {
        //SDM_RES = 0x18;   //400R, R19[4:3]=11
        SDM_RES = 0x10;   //200R, R19[4:3]=10
    }
    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_Array[CUR_FE_ID][19] = (R836_Array[CUR_FE_ID][19] & 0xE7) | SDM_RES;
    R836_I2C[CUR_FE_ID].Data    = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Xtal Div setting
    if (R836_Standard == R836_STD_SIZE) { //for cal, RingPLL not support xtal div2
        R836_XtalDiv[CUR_FE_ID] = R836_XTAL_DIV1;
        R836_Array[CUR_FE_ID][16] = R836_Array[CUR_FE_ID][16] & 0xFB; //b2=0
        PLL_Ref = R836_Xtal;
    } else if (R836_Standard < R836_ATV_SIZE) {    //for A normal operation

#if(R836_Xtal==16000)
        u2XalDivJudge = (UINT16)(LO_Freq / 1000 / 8);
#elif(R836_Xtal==24000)
        u2XalDivJudge = (UINT16)(LO_Freq / 1000 / 12);
#elif(R836_Xtal==27000)
        u2XalDivJudge = (UINT16)(LO_Freq / 13500);
#endif
        u1XtalDivRemain = (UINT8)(u2XalDivJudge % 2);
        if (u1XtalDivRemain == 1) { //odd
            R836_XtalDiv[CUR_FE_ID] = R836_XTAL_DIV1;
            R836_Array[CUR_FE_ID][16] = R836_Array[CUR_FE_ID][16] & 0xFB; //b2=0
            PLL_Ref = R836_Xtal;
        } else {  // div2, note that agc clk also div2
            R836_XtalDiv[CUR_FE_ID] = R836_XTAL_DIV2;
            R836_Array[CUR_FE_ID][16] |= 0x04;   //b2=1
            PLL_Ref = R836_Xtal / 2;
        }
    } else {
        if (LO_Freq < (432000 + R836_IF_HIGH)) {
            R836_XtalDiv[CUR_FE_ID] = R836_XTAL_DIV2;
            R836_Array[CUR_FE_ID][16] |= 0x04;   //b2=1
            PLL_Ref = R836_Xtal / 2;
        } else {
            R836_XtalDiv[CUR_FE_ID] = R836_XTAL_DIV1;
            R836_Array[CUR_FE_ID][16] = R836_Array[CUR_FE_ID][16] & 0xFB; //b2=0
            PLL_Ref = R836_Xtal;
        }
    }

    R836_I2C[CUR_FE_ID].RegAddr = 0x10;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Divider num
    R836_I2C[CUR_FE_ID].RegAddr = 0x10;
    R836_Array[CUR_FE_ID][16] &= 0x1F;
    R836_Array[CUR_FE_ID][16] |= (DivNum << 5);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    VCO_Freq = LO_Freq * MixDiv;
    Nint     = (UINT8)(VCO_Freq / 2 / PLL_Ref);
    VCO_Fra  = (UINT16)(VCO_Freq - 2 * PLL_Ref * Nint);

    //Boundary spur prevention
    if (VCO_Fra < PLL_Ref / 64)           //2*PLL_Ref/128
        VCO_Fra = 0;
    else if (VCO_Fra > PLL_Ref * 127 / 64) {  //2*PLL_Ref*127/128
        VCO_Fra = 0;
        Nint++;
    } else if ((VCO_Fra > PLL_Ref * 127 / 128) && (VCO_Fra < PLL_Ref)) //> 2*PLL_Ref*127/256,  < 2*PLL_Ref*128/256
        VCO_Fra = PLL_Ref * 127 / 128;      // VCO_Fra = 2*PLL_Ref*127/256
    else if ((VCO_Fra > PLL_Ref) && (VCO_Fra < PLL_Ref * 129 / 128)) //> 2*PLL_Ref*128/256,  < 2*PLL_Ref*129/256
        VCO_Fra = PLL_Ref * 129 / 128;      // VCO_Fra = 2*PLL_Ref*129/256
    else VCO_Fra = VCO_Fra;

    //Ni & Si
    Ni = (Nint - 13) / 4;
    Si = Nint - 4 * Ni - 13;
    R836_I2C[CUR_FE_ID].RegAddr = 0x14;
    R836_Array[CUR_FE_ID][20] = (Ni + (Si << 6));
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][20];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //pw_sdm
    R836_I2C[CUR_FE_ID].RegAddr = 0x12;
    R836_Array[CUR_FE_ID][18] &= 0xF7;
    if (VCO_Fra == 0) R836_Array[CUR_FE_ID][18] |= 0x08;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][18];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //SDM calculator
    while (VCO_Fra > 1) {
        if (VCO_Fra > (2 * PLL_Ref / Nsdm)) {
            SDM = SDM + 32768 / (Nsdm / 2);
            VCO_Fra = VCO_Fra - 2 * PLL_Ref / Nsdm;
            if (Nsdm >= 0x8000) break;
        }
        Nsdm = Nsdm << 1;
    }

    SDM16to9 = SDM >> 8;
    SDM8to1 =  SDM - (SDM16to9 << 8);

    R836_I2C[CUR_FE_ID].RegAddr = 0x16;
    R836_Array[CUR_FE_ID][22] = (UINT8)SDM16to9;
    R836_I2C[CUR_FE_ID].Data    = R836_Array[CUR_FE_ID][22];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x15;
    R836_Array[CUR_FE_ID][21] = (UINT8)SDM8to1;
    R836_I2C[CUR_FE_ID].Data    = R836_Array[CUR_FE_ID][21];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    if (R836_XtalDiv[CUR_FE_ID] == R836_XTAL_DIV2) R836_Delay_MS(20);
    else R836_Delay_MS(10);

    for (VCO_current_trial = 0; VCO_current_trial < 3; VCO_current_trial++) {
        //check PLL lock status
        R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
        R836_I2C_Len[CUR_FE_ID].Len = 3;
        if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
            R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
        }

        if ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x00) {
            R836_I2C[CUR_FE_ID].RegAddr = 0x12;
            R836_Array[CUR_FE_ID][18] = (R836_Array[CUR_FE_ID][18] & 0x1F) | ((2 - VCO_current_trial) << 5);  //increase VCO current
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][18];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
			R836_Delay_MS(10);
        } else {
            break;
        }
    }

    if (VCO_current_trial >= 2) {
		R836_Delay_MS(10);
        //check PLL lock status
        R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
        R836_I2C_Len[CUR_FE_ID].Len = 3;
        if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
            R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
        }

        if ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x00) {
            XTAL_POW1 = 0x10;        //low,       R16[4]=1
            XTAL_POW0 = 0x00;        //highest,   R15[6:5]=00

            R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x9F) | XTAL_POW0;
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            R836_I2C[CUR_FE_ID].RegAddr = 0x10;
            R836_Array[CUR_FE_ID][16] = (R836_Array[CUR_FE_ID][16] & 0xEF) | XTAL_POW1;
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
        }
    }

    //set pll autotune = slow (2'b11)
    R836_I2C[CUR_FE_ID].RegAddr = 0x1D;
    R836_Array[CUR_FE_ID][29] = (R836_Array[CUR_FE_ID][29] & 0x3F) | 0xC0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][29];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //restore TF, NA det setting
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = (R836_Array[CUR_FE_ID][1] & 0xFE) | u1RfFlag;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x7F) | u1PulseFlag;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;

}


R836_ErrCode R836_MUX(UINT32 LO_KHz, UINT32 RF_KHz, R836_Standard_Type R836_Standard) {
    UINT8 Reg08_IMR_Gain   = 0;
    UINT8 Reg09_IMR_Phase  = 0;
    UINT8 Reg03_IMR_Iqcap  = 0;

    Freq_Info1[CUR_FE_ID] = R836_Freq_Sel(LO_KHz, RF_KHz, R836_Standard);

    // LNA band (depend on RF_KHz)
    R836_I2C[CUR_FE_ID].RegAddr = 0x05;
    R836_Array[CUR_FE_ID][5] = (R836_Array[CUR_FE_ID][5] & 0x9F) | Freq_Info1[CUR_FE_ID].LNA_BAND;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // RF Polyfilter
    R836_I2C[CUR_FE_ID].RegAddr = 0x19;
    R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0x3F) | Freq_Info1[CUR_FE_ID].RF_POLY;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][25];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // LNA Cap
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = (R836_Array[CUR_FE_ID][1] & 0x07) | (Freq_Info1[CUR_FE_ID].LPF_CAP << 3);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_Chip == R836_R) {
        // LNA Notch
        R836_I2C[CUR_FE_ID].RegAddr = 0x02;
        R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xF0) | (Freq_Info1[CUR_FE_ID].LPF_NOTCH);
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Set_IMR
        if (R836_IMR_done_flag[CUR_FE_ID] == R836_TRUE) {
            Reg08_IMR_Gain = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Gain_X & 0x2F;
            Reg09_IMR_Phase = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Phase_Y & 0x2F;
            Reg03_IMR_Iqcap = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Iqcap & 0x03;
        } else {
            Reg08_IMR_Gain = 0;
            Reg09_IMR_Phase = 0;
            Reg03_IMR_Iqcap = 0;
        }

        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xD0) | Reg08_IMR_Gain;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x09;
        R836_Array[CUR_FE_ID][9] = (R836_Array[CUR_FE_ID][9] & 0xD0) | Reg09_IMR_Phase;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][9];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else {
        // LNA Notch
        R836_I2C[CUR_FE_ID].RegAddr = 0x02;
        R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xE0) | (Freq_Info1[CUR_FE_ID].LPF_NOTCH);
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Set_IMR
        if (R836_IMR_done_flag[CUR_FE_ID] == R836_TRUE) {
            Reg08_IMR_Gain = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Gain_X & 0x3F;
            Reg09_IMR_Phase = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Phase_Y & 0x3F;
            Reg03_IMR_Iqcap = R836_IMR_Data[CUR_FE_ID][Freq_Info1[CUR_FE_ID].IMR_MEM].Iqcap & 0x03;
        } else {
            Reg08_IMR_Gain = 0;
            Reg09_IMR_Phase = 0;
            Reg03_IMR_Iqcap = 0;
        }

        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xC0) | Reg08_IMR_Gain;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x09;
        R836_Array[CUR_FE_ID][9] = (R836_Array[CUR_FE_ID][9] & 0xC0) | Reg09_IMR_Phase;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][9];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }
    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0xFC) | Reg03_IMR_Iqcap;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}


R836_ErrCode R836_SetTF(UINT32 u4FreqKHz, UINT8 u1TfType) {
    UINT8    u1FreqCount = 0;
    UINT32  u4Freq1 = 0;
    UINT32  u4Freq2 = 0;
    UINT32  u4Ratio;
    UINT8    u1TF_Set_Result1 = 0;
    UINT8    u1TF_Set_Result2 = 0;
    UINT8    u1TF_tmp1, u1TF_tmp2;
//	UINT8    u1TFCalNum = R836_TF_HIGH_NUM;

    if ((u4FreqKHz > 0) && (u4FreqKHz < R836_LNA_LOW_LOWEST[R836_SetTfType[CUR_FE_ID]])) {  //Ultra Low
        //	 u1TFCalNum = R836_TF_LOWEST_NUM;
        while ((u4FreqKHz < R836_TF_Freq_Lowest[u1TfType][u1FreqCount]) && (u1FreqCount < R836_TF_LOWEST_NUM)) {
            u1FreqCount++;
        }

        if (u1FreqCount == 0) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Lowest[u1TfType][0];
        } else if (u1FreqCount == R836_TF_LOWEST_NUM) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Lowest[u1TfType][R836_TF_LOWEST_NUM - 1];
        } else {
            u1TF_Set_Result1 = R836_TF_Result_Lowest[u1TfType][u1FreqCount - 1];
            u1TF_Set_Result2 = R836_TF_Result_Lowest[u1TfType][u1FreqCount];
            u4Freq1 = R836_TF_Freq_Lowest[u1TfType][u1FreqCount - 1];
            u4Freq2 = R836_TF_Freq_Lowest[u1TfType][u1FreqCount];

            //u4Ratio = (u4Freq1- u4FreqKHz)*100/(u4Freq1 - u4Freq2);
            //R836_TF[CUR_FE_ID] = u1TF_Set_Result1 + (UINT8)((u1TF_Set_Result2 - u1TF_Set_Result1)*u4Ratio/100);

            u1TF_tmp1 = ((u1TF_Set_Result1 & 0x40) >> 2) * 3 + (u1TF_Set_Result1 & 0x3F);  //b6 is 3xb4
            u1TF_tmp2 = ((u1TF_Set_Result2 & 0x40) >> 2) * 3 + (u1TF_Set_Result2 & 0x3F);
            u4Ratio = (u4Freq1 - u4FreqKHz) * 100 / (u4Freq1 - u4Freq2);
            R836_TF[CUR_FE_ID] = u1TF_tmp1 + (UINT8)((u1TF_tmp2 - u1TF_tmp1) * u4Ratio / 100);
            if (R836_TF[CUR_FE_ID] >= 0x40) R836_TF[CUR_FE_ID] = (R836_TF[CUR_FE_ID] + 0x10);

        }
    } else if ((u4FreqKHz >= R836_LNA_LOW_LOWEST[R836_SetTfType[CUR_FE_ID]]) && (u4FreqKHz < R836_LNA_MID_LOW[R836_SetTfType[CUR_FE_ID]])) {  //Low
        // u1TFCalNum = R836_TF_LOW_NUM;
        while ((u4FreqKHz < R836_TF_Freq_Low[u1TfType][u1FreqCount]) && (u1FreqCount < R836_TF_LOW_NUM)) {
            u1FreqCount++;
        }

        if (u1FreqCount == 0) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Low[u1TfType][0];
        } else if (u1FreqCount == R836_TF_LOW_NUM) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Low[u1TfType][R836_TF_LOW_NUM - 1];
        } else {
            u1TF_Set_Result1 = R836_TF_Result_Low[u1TfType][u1FreqCount - 1];
            u1TF_Set_Result2 = R836_TF_Result_Low[u1TfType][u1FreqCount];
            u4Freq1 = R836_TF_Freq_Low[u1TfType][u1FreqCount - 1];
            u4Freq2 = R836_TF_Freq_Low[u1TfType][u1FreqCount];

            //u4Ratio = (u4Freq1- u4FreqKHz)*100/(u4Freq1 - u4Freq2);
            //R836_TF[CUR_FE_ID] = u1TF_Set_Result1 + (UINT8)((u1TF_Set_Result2 - u1TF_Set_Result1)*u4Ratio/100);

            u1TF_tmp1 = ((u1TF_Set_Result1 & 0x40) >> 2) + (u1TF_Set_Result1 & 0x3F);  //b6 is 1xb4
            u1TF_tmp2 = ((u1TF_Set_Result2 & 0x40) >> 2) + (u1TF_Set_Result2 & 0x3F);
            u4Ratio = (u4Freq1 - u4FreqKHz) * 100 / (u4Freq1 - u4Freq2);
            R836_TF[CUR_FE_ID] = u1TF_tmp1 + (UINT8)((u1TF_tmp2 - u1TF_tmp1) * u4Ratio / 100);
            if (R836_TF[CUR_FE_ID] >= 0x40) R836_TF[CUR_FE_ID] = (R836_TF[CUR_FE_ID] + 0x30);
        }
    } else if ((u4FreqKHz >= R836_LNA_MID_LOW[R836_SetTfType[CUR_FE_ID]]) && (u4FreqKHz < R836_LNA_HIGH_MID[R836_SetTfType[CUR_FE_ID]])) {  //Mid
        // u1TFCalNum = R836_TF_MID_NUM;
        while ((u4FreqKHz < R836_TF_Freq_Mid[u1TfType][u1FreqCount]) && (u1FreqCount < R836_TF_MID_NUM)) {
            u1FreqCount++;
        }

        if (u1FreqCount == 0) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Mid[u1TfType][0];
        } else if (u1FreqCount == R836_TF_MID_NUM) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_Mid[u1TfType][R836_TF_MID_NUM - 1];
        } else {
            u1TF_Set_Result1 = R836_TF_Result_Mid[u1TfType][u1FreqCount - 1];
            u1TF_Set_Result2 = R836_TF_Result_Mid[u1TfType][u1FreqCount];
            u4Freq1 = R836_TF_Freq_Mid[u1TfType][u1FreqCount - 1];
            u4Freq2 = R836_TF_Freq_Mid[u1TfType][u1FreqCount];
            u4Ratio = (u4Freq1 - u4FreqKHz) * 100 / (u4Freq1 - u4Freq2);
            R836_TF[CUR_FE_ID] = u1TF_Set_Result1 + (UINT8)((u1TF_Set_Result2 - u1TF_Set_Result1) * u4Ratio / 100);
        }
    } else {  //HIGH
        //u1TFCalNum = R836_TF_HIGH_NUM;
        while ((u4FreqKHz < R836_TF_Freq_High[u1TfType][u1FreqCount]) && (u1FreqCount < R836_TF_HIGH_NUM)) {
            u1FreqCount++;
        }

        if (u1FreqCount == 0) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_High[u1TfType][0];
        } else if (u1FreqCount == R836_TF_HIGH_NUM) {
            R836_TF[CUR_FE_ID] = R836_TF_Result_High[u1TfType][R836_TF_HIGH_NUM - 1];
        } else {
            u1TF_Set_Result1 = R836_TF_Result_High[u1TfType][u1FreqCount - 1];
            u1TF_Set_Result2 = R836_TF_Result_High[u1TfType][u1FreqCount];
            u4Freq1 = R836_TF_Freq_High[u1TfType][u1FreqCount - 1];
            u4Freq2 = R836_TF_Freq_High[u1TfType][u1FreqCount];
            u4Ratio = (u4Freq1 - u4FreqKHz) * 100 / (u4Freq1 - u4Freq2);
            R836_TF[CUR_FE_ID] = u1TF_Set_Result1 + (UINT8)((u1TF_Set_Result2 - u1TF_Set_Result1) * u4Ratio / 100);
        }
    }


    R836_I2C[CUR_FE_ID].RegAddr = 0x00;
    R836_Array[CUR_FE_ID][0] = (R836_Array[CUR_FE_ID][0] & 0x80) | R836_TF[CUR_FE_ID];
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}


R836_ErrCode R836_IQ(R836_SectType *IQ_Pont) {
    R836_SectType Compare_IQ[3];
//	UINT8   VGA_Count = 0;
//	UINT8   VGA_Read = 0;
    UINT8   X_Direction;  // 1:X, 0:Y

    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0xF0) | 0x0F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    Compare_IQ[0].Gain_X  = R836_Array[CUR_FE_ID][8] & 0xC0;
    Compare_IQ[0].Phase_Y = R836_Array[CUR_FE_ID][9] & 0xC0;
    //Compare_IQ[0].Iqcap = R836_iniArray[3] & 0xFC;

    // Determine X or Y
    if (R836_IMR_Cross(&Compare_IQ[0], &X_Direction) != R836_RT_Success) return R836_RT_Fail;

    if (X_Direction == 1) {
        //compare and find min of 3 points. determine I/Q direction
        if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

        //increase step to find min value of this direction
        if (R836_CompreStep(&Compare_IQ[0], 0x08) != R836_RT_Success)  //X
            return R836_RT_Fail;
    } else {
        //compare and find min of 3 points. determine I/Q direction
        if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

        //increase step to find min value of this direction
        if (R836_CompreStep(&Compare_IQ[0], 0x09) != R836_RT_Success)  //Y
            return R836_RT_Fail;
    }

    //Another direction
    if (X_Direction == 1) {
        if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) //Y
            return R836_RT_Fail;

        //compare and find min of 3 points. determine I/Q direction
        if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

        //increase step to find min value of this direction
        if (R836_CompreStep(&Compare_IQ[0], 0x09) != R836_RT_Success)  //Y
            return R836_RT_Fail;
    } else {
        if (R836_IQ_Tree(Compare_IQ[0].Phase_Y, Compare_IQ[0].Gain_X, 0x09, &Compare_IQ[0]) != R836_RT_Success) //X
            return R836_RT_Fail;

        //compare and find min of 3 points. determine I/Q direction
        if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

        //increase step to find min value of this direction
        if (R836_CompreStep(&Compare_IQ[0], 0x08) != R836_RT_Success) //X
            return R836_RT_Fail;
    }


    //--- Check 3 points again---//
    if (X_Direction == 1) {
        if (R836_IQ_Tree(Compare_IQ[0].Phase_Y, Compare_IQ[0].Gain_X, 0x09, &Compare_IQ[0]) != R836_RT_Success) //X
            return R836_RT_Fail;
    } else {
        if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) //Y
            return R836_RT_Fail;
    }

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    //Section-9 check
    //if(R836_F_IMR(&Compare_IQ[0]) != R836_RT_Success)
    if (R836_Section(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    //clear IQ_Cap = 0
    Compare_IQ[0].Iqcap = R836_Array[CUR_FE_ID][3] & 0xFC;

    if (R836_IMR_Iqcap(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    *IQ_Pont = Compare_IQ[0];

    //reset gain/phase/iqcap control setting
    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] & 0xC0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x09;
    R836_Array[CUR_FE_ID][9] = R836_Array[CUR_FE_ID][9] & 0xC0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][9];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
    R836_Array[CUR_FE_ID][3] = R836_Array[CUR_FE_ID][3] & 0xFC;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}



//--------------------------------------------------------------------------------------------
// Purpose: record IMC results by input gain/phase location
//          then adjust gain or phase positive 1 step and negtive 1 step, both record results
// input: FixPot: phase or gain
//        FlucPot phase or gain
//        PotReg: 0x08 or 0x09
//        CompareTree: 3 IMR trace and results
// output: TREU or FALSE
//--------------------------------------------------------------------------------------------
R836_ErrCode R836_IQ_Tree(UINT8 FixPot, UINT8 FlucPot, UINT8 PotReg, R836_SectType *CompareTree) {
    UINT8 TreeCunt  = 0;
    UINT8 TreeTimes = 3;
    UINT8 PntReg    = 0;

    if (PotReg == 0x08) PntReg = 0x09; //phase control
    else PntReg = 0x08; //gain control

    for (TreeCunt = 0; TreeCunt < TreeTimes; TreeCunt++) {
        R836_I2C[CUR_FE_ID].RegAddr = PotReg;
        R836_I2C[CUR_FE_ID].Data    = FixPot;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = PntReg;
        R836_I2C[CUR_FE_ID].Data    = FlucPot;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        if (R836_Muti_Read(&CompareTree[TreeCunt].Value) != R836_RT_Success) return R836_RT_Fail;

        if (PotReg == 0x08) {
            CompareTree[TreeCunt].Gain_X  = FixPot;
            CompareTree[TreeCunt].Phase_Y = FlucPot;
        } else {
            CompareTree[TreeCunt].Phase_Y  = FixPot;
            CompareTree[TreeCunt].Gain_X = FlucPot;
        }

        if (TreeCunt == 0)   //try right-side point
            FlucPot++;
        else if (TreeCunt == 1) { //try left-side point
            if ((FlucPot & 0x1F) == 1) { //if absolute location is 1, change I/Q direction
                if (FlucPot & 0x20) { //b[5]:I/Q selection. 0:Q-path, 1:I-path
                    FlucPot = (FlucPot & 0xC0) | 0x01;
                } else {
                    FlucPot = (FlucPot & 0xC0) | 0x21;
                }
            } else FlucPot = FlucPot - 2;

        }
    }

    return R836_RT_Success;
}




//-----------------------------------------------------------------------------------/
// Purpose: compare IMC result aray [0][1][2], find min value and store to CorArry[0]
// input: CorArry: three IMR data array
// output: TRUE or FALSE
//-----------------------------------------------------------------------------------/
R836_ErrCode R836_CompreCor(R836_SectType *CorArry) {
    UINT8 CompCunt = 0;
    R836_SectType CorTemp;

    for (CompCunt = 3; CompCunt > 0; CompCunt--) {
        if (CorArry[0].Value > CorArry[CompCunt - 1].Value) { //compare IMC result [0][1][2], find min value
            CorTemp = CorArry[0];
            CorArry[0] = CorArry[CompCunt - 1];
            CorArry[CompCunt - 1] = CorTemp;
        }
    }

    return R836_RT_Success;
}


//-------------------------------------------------------------------------------------//
// Purpose: if (Gain<9 or Phase<9), Gain+1 or Phase+1 and compare with min value
//          new < min => update to min and continue
//          new > min => Exit
// input: StepArry: three IMR data array
//        Pace: gain or phase register
// output: TRUE or FALSE
//-------------------------------------------------------------------------------------//
R836_ErrCode R836_CompreStep(R836_SectType *StepArry, UINT8 Pace) {
    R836_SectType StepTemp;

    //min value already saved in StepArry[0]
    StepTemp.Phase_Y = StepArry[0].Phase_Y;
    StepTemp.Gain_X  = StepArry[0].Gain_X;
    //StepTemp.Iqcap  = StepArry[0].Iqcap;

    while (((StepTemp.Gain_X & 0x1F) < R836_IMR_TRIAL) && ((StepTemp.Phase_Y & 0x1F) < R836_IMR_TRIAL))  {
        if (Pace == 0x08) StepTemp.Gain_X++;
        else StepTemp.Phase_Y++;

        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_I2C[CUR_FE_ID].Data    = StepTemp.Gain_X;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x09;
        R836_I2C[CUR_FE_ID].Data    = StepTemp.Phase_Y;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        if (R836_Muti_Read(&StepTemp.Value) != R836_RT_Success) return R836_RT_Fail;

        if (StepTemp.Value <= StepArry[0].Value) {
            StepArry[0].Gain_X  = StepTemp.Gain_X;
            StepArry[0].Phase_Y = StepTemp.Phase_Y;
            //StepArry[0].Iqcap = StepTemp.Iqcap;
            StepArry[0].Value   = StepTemp.Value;
        } else if ((StepTemp.Value - 2 * R836_ADC_READ_COUNT) > StepArry[0].Value) {
            break;
        }

    } //end of while()

    return R836_RT_Success;
}


//-----------------------------------------------------------------------------------/
// Purpose: read multiple IMC results for stability
// input: IMR_Reg: IMC result address
//        IMR_Result_Data: result
// output: TRUE or FALSE
//-----------------------------------------------------------------------------------/
R836_ErrCode R836_Muti_Read(UINT8 *IMR_Result_Data) {
#if (ADC_MULTI_READ==3)
    UINT8 ReadCunt     = 0;
    UINT16 ReadAmount  = 0;
    UINT8 ReadMax = 0;
    UINT8 ReadMin = 255;
    UINT8 ReadData = 0;

    R836_Delay_MS(R836_ADC_READ_DELAY); //3

    for (ReadCunt = 0; ReadCunt < (R836_ADC_READ_COUNT + 2); ReadCunt++) {
        R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
        R836_I2C_Len[CUR_FE_ID].Len = 2;              // read 0x01
        if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
            R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
        }

        ReadData = (R836_I2C_Len[CUR_FE_ID].Data[1] & 0x3F);

        ReadAmount = ReadAmount + (UINT16)ReadData;

        if (ReadData < ReadMin) ReadMin = ReadData;

        if (ReadData > ReadMax) ReadMax = ReadData;
    }
    *IMR_Result_Data = (UINT8)(ReadAmount - (UINT16)ReadMax - (UINT16)ReadMin);
#else
    R836_Delay_MS(R836_ADC_READ_DELAY);

    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = 2;              // read 0x01
    if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
        R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
    }
    *IMR_Result_Data = (R836_I2C_Len[CUR_FE_ID].Data[1] & 0x3F);
#endif

    return R836_RT_Success;
}


R836_ErrCode R836_Section(R836_SectType *IQ_Pont) {
    R836_SectType Compare_IQ[3];
    R836_SectType Compare_Bet[3];

    //Try X-1 column and save min result to Compare_Bet[0]
    if ((IQ_Pont->Gain_X & 0x1F) == 0x00) {
        Compare_IQ[0].Gain_X = ((IQ_Pont->Gain_X) & 0xDF) + 1;  //Q-path, Gain=1
    } else {
        Compare_IQ[0].Gain_X  = IQ_Pont->Gain_X - 1;  //left point
    }
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success)  // y-direction
        return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[0].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[0].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[0].Value = Compare_IQ[0].Value;

    //Try X column and save min result to Compare_Bet[1]
    Compare_IQ[0].Gain_X = IQ_Pont->Gain_X;
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[1].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[1].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[1].Value = Compare_IQ[0].Value;

    //Try X+1 column and save min result to Compare_Bet[2]
    if ((IQ_Pont->Gain_X & 0x1F) == 0x00)		Compare_IQ[0].Gain_X = ((IQ_Pont->Gain_X) | 0x20) + 1;  //I-path, Gain=1
    else Compare_IQ[0].Gain_X = IQ_Pont->Gain_X + 1;
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[2].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[2].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[2].Value = Compare_IQ[0].Value;

    if (R836_CompreCor(&Compare_Bet[0]) != R836_RT_Success) return R836_RT_Fail;

    *IQ_Pont = Compare_Bet[0];

    return R836_RT_Success;
}


R836_ErrCode R836_IMR_Cross(R836_SectType *IQ_Pont, UINT8 *X_Direct) {

    R836_SectType Compare_Cross[9]; //(0,0)(0,Q-1)(0,I-1)(Q-1,0)(I-1,0)+(0,Q-2)(0,I-2)(Q-2,0)(I-2,0)
    R836_SectType Compare_Temp;
    UINT8 CrossCount = 0;
    UINT8 Reg08 = R836_Array[CUR_FE_ID][8] & 0xC0;
    UINT8 Reg09 = R836_Array[CUR_FE_ID][9] & 0xC0;

    //memset(&Compare_Temp,0, sizeof(R836_SectType));
    Compare_Temp.Gain_X = 0;
    Compare_Temp.Phase_Y = 0;
    Compare_Temp.Iqcap = 0;
    Compare_Temp.Value = 255;

    for (CrossCount = 0; CrossCount < 9; CrossCount++) {

        if (CrossCount == 0) {
            Compare_Cross[CrossCount].Gain_X = Reg08;
            Compare_Cross[CrossCount].Phase_Y = Reg09;
        } else if (CrossCount == 1) {
            Compare_Cross[CrossCount].Gain_X = Reg08;       //0
            Compare_Cross[CrossCount].Phase_Y = Reg09 + 1;  //Q-1
        } else if (CrossCount == 2) {
            Compare_Cross[CrossCount].Gain_X = Reg08;               //0
            Compare_Cross[CrossCount].Phase_Y = (Reg09 | 0x20) + 1; //I-1
        } else if (CrossCount == 3) {
            Compare_Cross[CrossCount].Gain_X = Reg08 + 1; //Q-1
            Compare_Cross[CrossCount].Phase_Y = Reg09;
        } else if (CrossCount == 4) {
            Compare_Cross[CrossCount].Gain_X = (Reg08 | 0x20) + 1; //I-1
            Compare_Cross[CrossCount].Phase_Y = Reg09;
        } else if (CrossCount == 5) {
            Compare_Cross[CrossCount].Gain_X = Reg08;       //0
            Compare_Cross[CrossCount].Phase_Y = Reg09 + 2;  //Q-2
        } else if (CrossCount == 6) {
            Compare_Cross[CrossCount].Gain_X = Reg08;               //0
            Compare_Cross[CrossCount].Phase_Y = (Reg09 | 0x20) + 2; //I-2
        } else if (CrossCount == 7) {
            Compare_Cross[CrossCount].Gain_X = Reg08 + 2; //Q-2
            Compare_Cross[CrossCount].Phase_Y = Reg09;
        } else if (CrossCount == 8) {
            Compare_Cross[CrossCount].Gain_X = (Reg08 | 0x20) + 2; //I-2
            Compare_Cross[CrossCount].Phase_Y = Reg09;
        }

        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_I2C[CUR_FE_ID].Data    = Compare_Cross[CrossCount].Gain_X;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x09;
        R836_I2C[CUR_FE_ID].Data    = Compare_Cross[CrossCount].Phase_Y;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        if (R836_Muti_Read(&Compare_Cross[CrossCount].Value) != R836_RT_Success) return R836_RT_Fail;

        if (Compare_Cross[CrossCount].Value < Compare_Temp.Value) {
            Compare_Temp.Value = Compare_Cross[CrossCount].Value;
            Compare_Temp.Gain_X = Compare_Cross[CrossCount].Gain_X;
            Compare_Temp.Phase_Y = Compare_Cross[CrossCount].Phase_Y;
        }
    } //end for loop


    if (((Compare_Temp.Phase_Y & 0x3F) == 0x01) || (Compare_Temp.Phase_Y & 0x3F) == 0x02) {  //phase Q1 or Q2
        *X_Direct = (UINT8)0;
        IQ_Pont[0].Gain_X = Compare_Cross[0].Gain_X;    //0
        IQ_Pont[0].Phase_Y = Compare_Cross[0].Phase_Y; //0
        IQ_Pont[0].Value = Compare_Cross[0].Value;

        IQ_Pont[1].Gain_X = Compare_Cross[1].Gain_X;    //0
        IQ_Pont[1].Phase_Y = Compare_Cross[1].Phase_Y; //Q1
        IQ_Pont[1].Value = Compare_Cross[1].Value;

        IQ_Pont[2].Gain_X = Compare_Cross[5].Gain_X;   //0
        IQ_Pont[2].Phase_Y = Compare_Cross[5].Phase_Y; //Q2
        IQ_Pont[2].Value = Compare_Cross[5].Value;
    } else if (((Compare_Temp.Phase_Y & 0x3F) == 0x21) || (Compare_Temp.Phase_Y & 0x3F) == 0x22) {  //phase I1 or I2
        *X_Direct = (UINT8)0;
        IQ_Pont[0].Gain_X = Compare_Cross[0].Gain_X;    //0
        IQ_Pont[0].Phase_Y = Compare_Cross[0].Phase_Y; //0
        IQ_Pont[0].Value = Compare_Cross[0].Value;

        IQ_Pont[1].Gain_X = Compare_Cross[2].Gain_X;    //0
        IQ_Pont[1].Phase_Y = Compare_Cross[2].Phase_Y; //Q1
        IQ_Pont[1].Value = Compare_Cross[2].Value;

        IQ_Pont[2].Gain_X = Compare_Cross[6].Gain_X;   //0
        IQ_Pont[2].Phase_Y = Compare_Cross[6].Phase_Y; //Q2
        IQ_Pont[2].Value = Compare_Cross[6].Value;
    } else if (((Compare_Temp.Gain_X & 0x3F) == 0x01) || (Compare_Temp.Gain_X & 0x3F) == 0x02) {  //gain Q1 or Q2
        *X_Direct = (UINT8)1;
        IQ_Pont[0].Gain_X = Compare_Cross[0].Gain_X;    //0
        IQ_Pont[0].Phase_Y = Compare_Cross[0].Phase_Y; //0
        IQ_Pont[0].Value = Compare_Cross[0].Value;

        IQ_Pont[1].Gain_X = Compare_Cross[3].Gain_X;    //Q1
        IQ_Pont[1].Phase_Y = Compare_Cross[3].Phase_Y; //0
        IQ_Pont[1].Value = Compare_Cross[3].Value;

        IQ_Pont[2].Gain_X = Compare_Cross[7].Gain_X;   //Q2
        IQ_Pont[2].Phase_Y = Compare_Cross[7].Phase_Y; //0
        IQ_Pont[2].Value = Compare_Cross[7].Value;
    } else if (((Compare_Temp.Gain_X & 0x3F) == 0x21) || (Compare_Temp.Gain_X & 0x3F) == 0x22) {  //gain I1 or I2
        *X_Direct = (UINT8)1;
        IQ_Pont[0].Gain_X = Compare_Cross[0].Gain_X;    //0
        IQ_Pont[0].Phase_Y = Compare_Cross[0].Phase_Y; //0
        IQ_Pont[0].Value = Compare_Cross[0].Value;

        IQ_Pont[1].Gain_X = Compare_Cross[4].Gain_X;    //I1
        IQ_Pont[1].Phase_Y = Compare_Cross[4].Phase_Y; //0
        IQ_Pont[1].Value = Compare_Cross[4].Value;

        IQ_Pont[2].Gain_X = Compare_Cross[8].Gain_X;   //I2
        IQ_Pont[2].Phase_Y = Compare_Cross[8].Phase_Y; //0
        IQ_Pont[2].Value = Compare_Cross[8].Value;
    } else { //(0,0)
        *X_Direct = (UINT8)1;
        IQ_Pont[0].Gain_X = Compare_Cross[0].Gain_X;
        IQ_Pont[0].Phase_Y = Compare_Cross[0].Phase_Y;
        IQ_Pont[0].Value = Compare_Cross[0].Value;

        IQ_Pont[1].Gain_X = Compare_Cross[3].Gain_X;    //Q1
        IQ_Pont[1].Phase_Y = Compare_Cross[3].Phase_Y; //0
        IQ_Pont[1].Value = Compare_Cross[3].Value;

        IQ_Pont[2].Gain_X = Compare_Cross[4].Gain_X;   //I1
        IQ_Pont[2].Phase_Y = Compare_Cross[4].Phase_Y; //0
        IQ_Pont[2].Value = Compare_Cross[4].Value;
    }
    return R836_RT_Success;
}


//----------------------------------------------------------------------------------------//
// purpose: search surrounding points from previous point
//          try (x-1), (x), (x+1) columns, and find min IMR result point
// input: IQ_Pont: previous point data(IMR Gain, Phase, ADC Result, RefRreq)
//                 will be updated to final best point
// output: TRUE or FALSE
//----------------------------------------------------------------------------------------//
R836_ErrCode R836_F_IMR(R836_SectType *IQ_Pont) {
    R836_SectType Compare_IQ[3];
    R836_SectType Compare_Bet[3];
//	UINT8 VGA_Count = 0;
//	UINT8 VGA_Read = 0;

    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0xF0) | 0x0F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Try X-1 column and save min result to Compare_Bet[0]
    if ((IQ_Pont->Gain_X & 0x1F) == 0x00) {
        Compare_IQ[0].Gain_X = ((IQ_Pont->Gain_X) & 0xDF) + 1;  //Q-path, Gain=1
    } else {
        Compare_IQ[0].Gain_X  = IQ_Pont->Gain_X - 1;  //left point
    }
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success)  // y-direction
        return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[0].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[0].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[0].Value = Compare_IQ[0].Value;

    //Try X column and save min result to Compare_Bet[1]
    Compare_IQ[0].Gain_X = IQ_Pont->Gain_X;
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[1].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[1].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[1].Value = Compare_IQ[0].Value;

    //Try X+1 column and save min result to Compare_Bet[2]
    if ((IQ_Pont->Gain_X & 0x1F) == 0x00)		Compare_IQ[0].Gain_X = ((IQ_Pont->Gain_X) | 0x20) + 1;  //I-path, Gain=1
    else Compare_IQ[0].Gain_X = IQ_Pont->Gain_X + 1;
    Compare_IQ[0].Phase_Y = IQ_Pont->Phase_Y;

    if (R836_IQ_Tree(Compare_IQ[0].Gain_X, Compare_IQ[0].Phase_Y, 0x08, &Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_CompreCor(&Compare_IQ[0]) != R836_RT_Success) return R836_RT_Fail;

    Compare_Bet[2].Gain_X = Compare_IQ[0].Gain_X;
    Compare_Bet[2].Phase_Y = Compare_IQ[0].Phase_Y;
    Compare_Bet[2].Value = Compare_IQ[0].Value;

    if (R836_CompreCor(&Compare_Bet[0]) != R836_RT_Success) return R836_RT_Fail;

    //clear IQ_Cap = 0
    Compare_Bet[0].Iqcap = R836_Array[CUR_FE_ID][3] & 0xFC;

    if (R836_IMR_Iqcap(&Compare_Bet[0]) != R836_RT_Success) return R836_RT_Fail;

    *IQ_Pont = Compare_Bet[0];

    return R836_RT_Success;
}


R836_ErrCode R836_IMR_Iqcap(R836_SectType *IQ_Point)   {
    R836_SectType Compare_Temp;
    int i = 0;

    //Set Gain/Phase to right setting
    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
    R836_I2C[CUR_FE_ID].Data = IQ_Point->Gain_X;
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x09;
    R836_I2C[CUR_FE_ID].Data = IQ_Point->Phase_Y;
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //try iqcap
    for (i = 0; i < 3; i++) {
        Compare_Temp.Iqcap = (UINT8)i;
        R836_I2C[CUR_FE_ID].RegAddr = 0x03;
        R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0xFC) | Compare_Temp.Iqcap;  //**
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        if (R836_Muti_Read(&(Compare_Temp.Value)) != R836_RT_Success) return R836_RT_Fail;

        if (Compare_Temp.Value < IQ_Point->Value) {
            IQ_Point->Value = Compare_Temp.Value;
            IQ_Point->Iqcap = Compare_Temp.Iqcap;
        }
    }

    return R836_RT_Success;
}


R836_ErrCode R836_GPIO(R836_GPIO_Type R836_GPIO_Conrl) {
    //R19[0]=0
    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_Array[CUR_FE_ID][19] = R836_Array[CUR_FE_ID][19] & 0xFE;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //R15[0]
    if (R836_GPIO_Conrl == R836_HI_SIG) R836_Array[CUR_FE_ID][15] |= 0x01;   //high
    else R836_Array[CUR_FE_ID][15] &= 0xFE;  //low

    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}


R836_ErrCode R836_SetStandard(R836_Standard_Type RT_Standard) {
    UINT8 u1FilCalGap = 8;

    Sys_Info1[CUR_FE_ID] = R836_Sys_Sel(RT_Standard);

    // Filter Calibration
    if (RT_Standard < R836_ATV_SIZE)    //ATV
        u1FilCalGap = R836_Fil_Cal_Gap[CUR_FE_ID];
    else u1FilCalGap = 8;

    if (R836_Fil_Cal_flag[CUR_FE_ID][RT_Standard] == R836_FALSE) {
        R836_Fil_Cal_code[CUR_FE_ID][RT_Standard] = R836_Filt_Cal_ADC(Sys_Info1[CUR_FE_ID].FILT_CAL_IF, Sys_Info1[CUR_FE_ID].BW, u1FilCalGap);
        R836_Fil_Cal_BW[CUR_FE_ID][RT_Standard] = R836_Bandwidth[CUR_FE_ID];
        R836_Fil_Cal_flag[CUR_FE_ID][RT_Standard] = R836_TRUE;
        R836_Fil_Cal_LpfLsb[CUR_FE_ID][RT_Standard] = R836_Lpf_Lsb[CUR_FE_ID];  //respin

        //Reset register and Array
        if (R836_InitReg() != R836_RT_Success)        return R836_RT_Fail;
    }

    if (RT_Standard != R836_pre_standard[CUR_FE_ID]) {
        if (R836_InitReg() != R836_RT_Success)      return R836_RT_Fail;

        // Set TF current
        R836_I2C[CUR_FE_ID].RegAddr = 0x03;
        R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0xBF) | Sys_Info1[CUR_FE_ID].TF_CUR;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set Filter current
        R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
        R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0x9F) | Sys_Info1[CUR_FE_ID].FILT_CUR;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set Switch Buffer current
        R836_I2C[CUR_FE_ID].RegAddr = 0x04;
        R836_Array[CUR_FE_ID][4] = (R836_Array[CUR_FE_ID][4] & 0xFB) | Sys_Info1[CUR_FE_ID].SWBUF_CUR;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][4];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set Filter Comp
        R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
        R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x9F) | Sys_Info1[CUR_FE_ID].FILT_COMP;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set sw cap clk
        R836_I2C[CUR_FE_ID].RegAddr = 0x12;
        R836_Array[CUR_FE_ID][18] = (R836_Array[CUR_FE_ID][18] & 0xFC) | Sys_Info1[CUR_FE_ID].SWCAP_CLK;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][18];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set NA det power
        R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
        R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x7F) | Sys_Info1[CUR_FE_ID].NA_PWR_DET;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set LNA det mode & NA_Discharge
        R836_I2C[CUR_FE_ID].RegAddr = 0x1F;
        R836_Array[CUR_FE_ID][31] = (R836_Array[CUR_FE_ID][31] & 0xE2) | Sys_Info1[CUR_FE_ID].LNA_DET_MODE | Sys_Info1[CUR_FE_ID].NA_DISCHARGE;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][31];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set AGC clk
        R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
        R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | Sys_Info1[CUR_FE_ID].AGC_CLK;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set RF Buf Current
        R836_I2C[CUR_FE_ID].RegAddr = 0x04;
        R836_Array[CUR_FE_ID][4] = (R836_Array[CUR_FE_ID][4] & 0x7F) | Sys_Info1[CUR_FE_ID].RF_BUF_CUR;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][4];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // Set SD IM
        R836_I2C[CUR_FE_ID].RegAddr = 0x03;
        R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0xF3) | Sys_Info1[CUR_FE_ID].SD_IM;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }
    R836_pre_standard[CUR_FE_ID] = RT_Standard;

    // Set Filter Auto Ext
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0xEF) | Sys_Info1[CUR_FE_ID].FILT_EXT_ENA;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (Sys_Info1[CUR_FE_ID].FILT_EXT_ENA == 0x10) {  //(%)
        if (R836_Fil_Cal_code[CUR_FE_ID][RT_Standard] < 2)  R836_Fil_Cal_code[CUR_FE_ID][RT_Standard] = 2;

        if ((Sys_Info1[CUR_FE_ID].FILT_EXT_POINT & 0x02) == 0x00) {  //HPF+3
            if (Sys_Info1[CUR_FE_ID].HPF_COR > 12)  {Sys_Info1[CUR_FE_ID].HPF_COR = 12; }
        } else {  //HPF+1
            if (Sys_Info1[CUR_FE_ID].HPF_COR > 14)  {Sys_Info1[CUR_FE_ID].HPF_COR = 15; }
        }
    }

    if (R836_Chip == R836_R) {
        // Set LPF Lsb bit
        R836_I2C[CUR_FE_ID].RegAddr = 0x06;
        R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] & 0xF7) | (R836_Fil_Cal_LpfLsb[CUR_FE_ID][RT_Standard] << 3);
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }

    // Set LPF fine code
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | R836_Fil_Cal_code[CUR_FE_ID][RT_Standard];
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set LPF coarse BW
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x9F) | R836_Fil_Cal_BW[CUR_FE_ID][RT_Standard];
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set HPF corner & 1.7M mode
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x70) | Sys_Info1[CUR_FE_ID].HPF_COR | Sys_Info1[CUR_FE_ID].V17M;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set Filter 3dB
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) | Sys_Info1[CUR_FE_ID].FILT_3DB;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set Filter Ext Condition (%)
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF8) | 0x04 | Sys_Info1[CUR_FE_ID].FILT_EXT_POINT;   //ext both HPF/LPF
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_Chip == R836_R) {
        //Set HPF notch
        R836_I2C[CUR_FE_ID].RegAddr = 0x06;
        R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] & 0xEF) | Sys_Info1[CUR_FE_ID].HPF_NOTCH;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }

    // Record SW Version
    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0xF0) | R836_VER_NUM;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Record init flag
    R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
    R836_Array[CUR_FE_ID][26] = ((R836_Array[CUR_FE_ID][26] & 0xF0) | (R836_Initial_done_flag[CUR_FE_ID] << 1) | (R836_Fil_Cal_flag[CUR_FE_ID][RT_Standard] << 2)
                                 | R836_IMR_done_flag[CUR_FE_ID] | (R836_DetectTfType[CUR_FE_ID] << 3));
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_Chip == R836_R)  {
        //disable IF_AGC read, R8[7]=0
        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] & 0x7F;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //ADC power off, R12[7]=1
        R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
        R836_Array[CUR_FE_ID][12] = R836_Array[CUR_FE_ID][12] | 0x80;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }

    return R836_RT_Success;
}


UINT8  R836_Filt_Cal_ADC(UINT32 IF_Freq, UINT8 R836_BW, UINT8 FilCal_Gap) {
    UINT8     u1FilterCodeResult = 0;
    UINT8     u1FilterCode = 0;
    UINT8     u1FilterCalValue = 0;
    UINT8     u1FilterCalValuePre = 0;
    UINT8     initial_cnt = 0;
    UINT8     i = 0;
    UINT32   RingVCO = 0;
    UINT32   RingFreq = 72000;
    UINT32   RingRef = R836_Xtal;
    UINT8     divnum_ring = 0;
    UINT8   VGA_Count = 0;
    UINT8   VGA_Read = 0;

    if (R836_Xtal == 16000)  //16M
        divnum_ring = 11;
    else if (R836_Xtal == 24000) //24M
        divnum_ring = 2;
    else if (R836_Xtal == 27000) //27M
        divnum_ring = 0;
    else divnum_ring = 11;

    RingVCO = (16 + divnum_ring) * 8 * RingRef;
    RingFreq = RingVCO / 48;

    //Write initial reg before doing calibration
    if (R836_InitReg() != R836_RT_Success)        return R836_RT_Fail;

    if (R836_Cal_Prepare(R836_LPF_CAL) != R836_RT_Success)      return R836_RT_Fail;

    //Set Ring PLL, (R24, R25)
    R836_I2C[CUR_FE_ID].RegAddr = 0x18;
    R836_Array[CUR_FE_ID][24] = (R836_Array[CUR_FE_ID][24] & 0x00) | 0x80 | divnum_ring;    //pre div=6 & div_num
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0x00) | 0x8B;  //out div=8, RF poly=low band, power=min_lp
    if (RingVCO >= 3200000) R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] & 0xDF);   //vco_band=high, R25[5]=0
    else R836_Array[CUR_FE_ID][25] = (R836_Array[CUR_FE_ID][25] | 0x20);      //vco_band=low, R25[5]=1

    R836_I2C[CUR_FE_ID].RegAddr = 0x19;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][25];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    //Must do before PLL()
    if (R836_MUX(RingFreq + IF_Freq, RingFreq, R836_STD_SIZE) != R836_RT_Success)     //FilCal MUX (LO_Freq, RF_Freq)
        return R836_RT_Fail;

    //Set PLL
    if (R836_PLL((RingFreq + IF_Freq), R836_STD_SIZE) != R836_RT_Success)   //FilCal PLL
        return R836_RT_Fail;

    //-----below must set after R836_MUX()-------//
    //Set LNA TF for RF=72MHz. no use
    if ((R836_SetTfType[CUR_FE_ID] == R836_TF_NARROW) || (R836_SetTfType[CUR_FE_ID] == R836_TF_NARROW_ATSC)) {   //UL use 270n setting
        R836_I2C[CUR_FE_ID].RegAddr = 0x00;
        R836_Array[CUR_FE_ID][0] = (R836_Array[CUR_FE_ID][0] & 0x80) | 0x1F;
    } else {
        R836_I2C[CUR_FE_ID].RegAddr = 0x00;
        R836_Array[CUR_FE_ID][0] = (R836_Array[CUR_FE_ID][0] & 0x80) | 0x00;
    }
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Adc=on; Vga code mode, Gain = -12dB
    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0x00) | 0x10;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // vcomp = 0
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x9F);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Set BW=8M, HPF corner narrowest; 1.7M disable
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x00);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //------- increase VGA power to let ADC read value significant ---------//
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | 0;  //filter code=0
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    for (VGA_Count = 0; VGA_Count < 16; VGA_Count++) {
        R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
        R836_I2C[CUR_FE_ID].Data    = (R836_Array[CUR_FE_ID][12] & 0xF0) + VGA_Count;
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(R836_VGA_DELAY); //

        if (R836_Muti_Read(&VGA_Read) != R836_RT_Success) return R836_RT_Fail;

        if (VGA_Read > 40 * R836_ADC_READ_COUNT) break;
    }

    //------- Try suitable BW --------//

    if (R836_BW == 0x60) //6M
        initial_cnt = 1;  //try 7M first
    else initial_cnt = 0;  //try 8M first

    for (i = initial_cnt; i < 3; i++) {
        if (i == 0) R836_Bandwidth[CUR_FE_ID] = 0x00; //8M
        else if (i == 1) R836_Bandwidth[CUR_FE_ID] = 0x40; //7M
        else R836_Bandwidth[CUR_FE_ID] = 0x60; //6M

        R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
        R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x00) | R836_Bandwidth[CUR_FE_ID];
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        // read code 0
        R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
        R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | 0;  //code 0
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(R836_FILTER_DELAY); //delay ms

        if (R836_Muti_Read(&u1FilterCalValuePre) != R836_RT_Success) return R836_RT_Fail;

        //read code 13
        R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
        R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | 13;  //code 13
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(R836_FILTER_DELAY); //delay ms

        if (R836_Muti_Read(&u1FilterCalValue) != R836_RT_Success) return R836_RT_Fail;

        if (u1FilterCalValuePre > (u1FilterCalValue + 8))  //suitable BW found
            break;
    }

    //-------- Try LPF filter code ---------//
    u1FilterCalValuePre = 0;
    for (u1FilterCode = 0; u1FilterCode < 16; u1FilterCode++) {
        R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
        R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | u1FilterCode;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_Delay_MS(R836_FILTER_DELAY); //delay ms

        if (R836_Muti_Read(&u1FilterCalValue) != R836_RT_Success) return R836_RT_Fail;

        if (u1FilterCode == 0) u1FilterCalValuePre = u1FilterCalValue;

        if ((u1FilterCalValue + FilCal_Gap * R836_ADC_READ_COUNT) < u1FilterCalValuePre) {
            u1FilterCodeResult = u1FilterCode;
            break;
        }

    }

    if (R836_Chip == R836_R)  {
        if (u1FilterCodeResult > 0) {   //try code-1 & lsb=1
            //extra LSB bit, R6[3]=1
            R836_I2C[CUR_FE_ID].RegAddr = 0x06;
            R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] | 0x08);
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
            R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | (u1FilterCodeResult - 1);
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            R836_Delay_MS(10); //delay ms

            if (R836_Muti_Read(&u1FilterCalValue) != R836_RT_Success) return R836_RT_Fail;

            if ((u1FilterCalValue + FilCal_Gap * R836_ADC_READ_COUNT) < u1FilterCalValuePre) {
                u1FilterCodeResult = u1FilterCodeResult - 1;
                R836_Lpf_Lsb[CUR_FE_ID] = 1;
            } else {
                //u1FilterCodeResult = u1FilterCodeResult;
                R836_Lpf_Lsb[CUR_FE_ID] = 0;
            }
        }
    }

    if (u1FilterCode == 16) u1FilterCodeResult = 15;

    return u1FilterCodeResult;

}

R836_ErrCode R836_SetFrequency(R836_Set_Info R836_INFO) {

    UINT32	LO_KHz;

    // Check Input Frequency Range
    if ((R836_INFO.RF_KHz < 40000) || (R836_INFO.RF_KHz > 1002000)) {
        return R836_RT_Fail;
    }

    if (R836_INFO.R836_Standard == R836_SECAM_L1_INV) LO_KHz = R836_INFO.RF_KHz - Sys_Info1[CUR_FE_ID].IF_KHz;
    else LO_KHz = R836_INFO.RF_KHz + Sys_Info1[CUR_FE_ID].IF_KHz;

    //Set MUX dependent var. Must do before PLL( )
    if (R836_MUX(LO_KHz, R836_INFO.RF_KHz, R836_INFO.R836_Standard) != R836_RT_Success)   //normal MUX
        return R836_RT_Fail;

    //Set PLL
    if (R836_PLL(LO_KHz, R836_INFO.R836_Standard) != R836_RT_Success) //noraml PLL
        return R836_RT_Fail;

    //Set TF
    if (R836_SetTF(R836_INFO.RF_KHz, R836_SetTfType[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_IMR_point_num[CUR_FE_ID] = Freq_Info1[CUR_FE_ID].IMR_MEM;

    //Q1.5K
    if (R836_INFO.RF_KHz < R836_LNA_MID_LOW[R836_TF_NARROW]) R836_Array[CUR_FE_ID][0] = R836_Array[CUR_FE_ID][0] | 0x80;   //on
    else R836_Array[CUR_FE_ID][0] = R836_Array[CUR_FE_ID][0] & 0x7F; //off
    R836_I2C[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //set Xtal AAC OFF
    R836_I2C[CUR_FE_ID].RegAddr = 0x04;
    R836_Array[CUR_FE_ID][4] = R836_Array[CUR_FE_ID][4] & 0xFD;   //OFF
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][4];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    //Get Sys-Freq parameter
    SysFreq_Info1[CUR_FE_ID] = R836_SysFreq_Sel(R836_INFO.R836_Standard, R836_INFO.RF_KHz);


    // Set LNA_TOP
    R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
    R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xF8) | (SysFreq_Info1[CUR_FE_ID].LNA_TOP);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set LNA VTHL
    R836_I2C[CUR_FE_ID].RegAddr = 0x0D;
    R836_Array[CUR_FE_ID][13] = (R836_Array[CUR_FE_ID][13] & 0x00) | SysFreq_Info1[CUR_FE_ID].LNA_VTH_L;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][13];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set MIXER TOP
    R836_I2C[CUR_FE_ID].RegAddr = 0x1C;
    R836_Array[CUR_FE_ID][28] = (R836_Array[CUR_FE_ID][28] & 0xF0) | (SysFreq_Info1[CUR_FE_ID].MIXER_TOP);
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][28];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set MIXER VTHL
    R836_I2C[CUR_FE_ID].RegAddr = 0x0E;
    R836_Array[CUR_FE_ID][14] = (R836_Array[CUR_FE_ID][14] & 0x00) | SysFreq_Info1[CUR_FE_ID].MIXER_VTH_L;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][14];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set RF TOP
    R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
    R836_Array[CUR_FE_ID][26] = (R836_Array[CUR_FE_ID][26] & 0x1F) | SysFreq_Info1[CUR_FE_ID].RF_TOP;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set Nrb TOP
    R836_I2C[CUR_FE_ID].RegAddr = 0x1C;
    R836_Array[CUR_FE_ID][28] = (R836_Array[CUR_FE_ID][28] & 0x0F) | SysFreq_Info1[CUR_FE_ID].NRB_TOP;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][28];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set Nrb BW
    R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
    R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0x3F) | SysFreq_Info1[CUR_FE_ID].NRB_BW;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set TF LPF
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = (R836_Array[CUR_FE_ID][1] & 0xFB) | SysFreq_Info1[CUR_FE_ID].BYP_LPF;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    if (R836_Chip == R836_R) {
        //RF discharge
        R836_I2C[CUR_FE_ID].RegAddr = 0x1F;
        R836_Array[CUR_FE_ID][31] = (R836_Array[CUR_FE_ID][31] & 0x1F) | SysFreq_Info1[CUR_FE_ID].RF_DISCHARGE;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][31];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //LNA mode     /*must override Xtal GM! */
        R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
        R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0xF7) | 0x08;  //disch
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //LNA pulse flag    /*must override Xtal GM!, Fixed at Disable */
        R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
        R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0xEF);  //disable
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //LNA img select /*fixed at  disch+img, R15[3]=1*/
        R836_I2C[CUR_FE_ID].RegAddr = 0x10;
        R836_Array[CUR_FE_ID][16] = (R836_Array[CUR_FE_ID][16] & 0xF7) | 0x08;   //disch+img
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][16];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //LNA discharge current
        R836_I2C[CUR_FE_ID].RegAddr = 0x05;
        R836_Array[CUR_FE_ID][5] = (R836_Array[CUR_FE_ID][5] & 0xE0) | SysFreq_Info1[CUR_FE_ID].LNA_DISCHARGE;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Img NRB TOP adder //*must set after R836_MUX() *//
        if (SysFreq_Info1[CUR_FE_ID].NRB_TOP_ADDER == 0) {
            R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xEF) | 0x00;  //nor, 0
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x7F) | 0x00;  //nor, 0
        } else if (SysFreq_Info1[CUR_FE_ID].NRB_TOP_ADDER == 1) {
            R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xEF) | 0x10;  //+3, 1
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x7F) | 0x00;  //+3, 0
        } else if (SysFreq_Info1[CUR_FE_ID].NRB_TOP_ADDER == 2) {
            R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xEF) | 0x00;  //+6, 0
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x7F) | 0x80;  //+6, 1
        } else {
            R836_Array[CUR_FE_ID][8] = (R836_Array[CUR_FE_ID][8] & 0xEF) | 0x10;  //+9, 1
            R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0x7F) | 0x80;  //+9, 1
        }

        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else {  //R836
        //Det Mode = Discharge; Current = 1
        R836_I2C[CUR_FE_ID].RegAddr = 0x1F;
        R836_Array[CUR_FE_ID][31] = (R836_Array[CUR_FE_ID][31] & 0x1E) | 0x21;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][31];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }


    //Set LT
    //if(R836_INFO.R836_LT==R836_LT_ON)
    if (R836_bLoopthrough[CUR_FE_ID]) {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] & 0xDF);   //LT power on
    } else {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] | 0x20);      //LT power off
    }
    R836_I2C[CUR_FE_ID].RegAddr = 0x17;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][23];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Set Clk Out
    if (R836_INFO.R836_ClkOutMode == R836_CLK_OUT_OFF) {
        R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] | 0x80);   //no clk out
    } else {
        R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0x7F);   //clk out
    }
    R836_I2C[CUR_FE_ID].RegAddr = 0x07;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //IF AGC1
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = R836_Array[CUR_FE_ID][30] & 0xEF;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_INFO.R836_Standard < R836_ATV_SIZE) {   //ATV

        if (R836_XtalDiv[CUR_FE_ID] == R836_XTAL_DIV1) {
            //AGC CLK to 500hz
            R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x28;  //[5:3]=101
        } else {
            //AGC CLK to 1khz
            R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x00;  //[5:3]=000
        }
        R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else { //DTV
        //Hys = 1.4+/-0.6
        R836_I2C[CUR_FE_ID].RegAddr = 0x06;
        R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] & 0xFB) | 0x00;  //[2]=0
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //NAT_det_sour = mixer buff out
        R836_I2C[CUR_FE_ID].RegAddr = 0x18;
        R836_Array[CUR_FE_ID][24] = (R836_Array[CUR_FE_ID][24] & 0xDF) | 0x00;  //[5]=0
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //AGC CLK to 1khz
        R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
        R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x00;  //[5:3]=000
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //for DVB-T2
        switch (R836_INFO.R836_Standard) {
        case R836_DVB_T2_6M:
        case R836_DVB_T2_7M:
        case R836_DVB_T2_8M:
        case R836_DVB_T2_1_7M:
        case R836_DVB_T2_10M:
        case R836_DVB_T2_6M_IF_5M:
        case R836_DVB_T2_7M_IF_5M:
        case R836_DVB_T2_8M_IF_5M:
        case R836_DVB_T2_1_7M_IF_5M:
#if 0 /* Reserve for FEF testing */
            R836_Delay_MS(100);

            //AGC clk
            R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
            if (R836_Chip == R836) R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x20;  //[5:3]=100, 125Hz
            else R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x38;  //[5:3]=111, 250Hz
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
#endif
            //VHF N+2 ACI
            if (R836_DTV_VHF_ACI2_ENHANCE == R836_TRUE) {
                if (R836_INFO.RF_KHz <= 300000) {   //VHF band
                    //Mixer Amp current: highest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
                    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] & 0xBF;
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //force sharp mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] | 0x20);  //[5]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //TF
                    if (R836_TF[CUR_FE_ID] != 0) {
                        R836_I2C[CUR_FE_ID].RegAddr = 0x00;
                        R836_Array[CUR_FE_ID][0] = (R836_Array[CUR_FE_ID][0] & 0x80) | (R836_TF[CUR_FE_ID] - 1);
                        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
                        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                    }
                } else { //UHF band
                    //Mixer Amp current: lowest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
                    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] | 0x40;
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //force plain mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }
            } else { //DTV_VHF_ACI2_ENHANCE==R836_FALSE
                //force plain mode
                R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
            }

            //Q1.5K
            if ((R836_INFO.RF_KHz >= 170000) && (R836_INFO.RF_KHz <= 210000)) {
                R836_I2C[CUR_FE_ID].RegAddr = 0x00;
                R836_Array[CUR_FE_ID][0] = R836_Array[CUR_FE_ID][0] & 0x7F; //off
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
            }

            //filter +3dB off
            R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
            R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) & 0xF7;   //R30[3]=0
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            //Lo buffer dc=highest
            R836_I2C[CUR_FE_ID].RegAddr = 0x07;
            R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0x9F) | 0x60;   //R7[6:5]=11
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            if (R836_Chip == R836) {
                if ((R836_INFO.RF_KHz >= 782000) && (R836_INFO.RF_KHz <= 790000)) {
                    //force sharp mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] | 0x20);  //[5]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //filter +3dB
                    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
                    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) | 0x08;   //R30[3]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //Lo buffer dc=lowest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x07;
                    R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0x9F) | 0x00;   //R7[6:5]=00
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }
            }  //end of if(R836 || R836)

#if(DTV_LTE_ONE_EQ==R836_TRUE)

            if (R836_Chip == R836_R) {
                if ((R836_INFO.RF_KHz >= 782000) && (R836_INFO.RF_KHz <= 790000)) {
                    //force sharp mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //R3[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] | 0x20);  //R2[5]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //filter +3dB
                    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
                    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) | 0x08;   //R30[3]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //AGC 1KHz
                    R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
                    R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xC7) | 0x00;  //R27[5:3]=000
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //Filter comp: OFF
                    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
                    R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] & 0xFB);  //R15[2]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }		else {
                    //Filter comp: ON
                    R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
                    R836_Array[CUR_FE_ID][15] = (R836_Array[CUR_FE_ID][15] | 0x04);  //R15[2]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }
            }  //end of if(R836R)

#endif
            break;

        case R836_DVB_T_6M:
        case R836_DVB_T_7M:
        case R836_DVB_T_8M:
        case R836_DVB_T_6M_IF_5M:
        case R836_DVB_T_7M_IF_5M:
        case R836_DVB_T_8M_IF_5M:

            //VHF N+2 ACI
            if (R836_DTV_VHF_ACI2_ENHANCE == R836_TRUE) {
                if (R836_INFO.RF_KHz <= 300000) { //VHF band
                    //Mixer Amp current: highest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
                    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] & 0xBF;
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //force sharp mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] | 0x20);  //[5]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //TF
                    if (R836_TF[CUR_FE_ID] != 0) {
                        R836_I2C[CUR_FE_ID].RegAddr = 0x00;
                        R836_Array[CUR_FE_ID][0] = (R836_Array[CUR_FE_ID][0] & 0x80) | (R836_TF[CUR_FE_ID] - 1);
                        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
                        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                    }
                } else {
                    //Mixer Amp current: lowest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x08;
                    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] | 0x40;
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //TF Auto
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0x7F);  //[7]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }
            } else { //DTV_VHF_ACI2_ENHANCE==R836_FALSE
                //TF Auto
                R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0x7F);  //[7]=0
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
            }

            //Q1.5K
            if ((R836_INFO.RF_KHz >= 170000) && (R836_INFO.RF_KHz <= 210000)) {
                R836_I2C[CUR_FE_ID].RegAddr = 0x00;
                R836_Array[CUR_FE_ID][0] = R836_Array[CUR_FE_ID][0] & 0x7F; //off
                R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][0];
                if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
            }

            //filter +3dB off
            R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
            R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) & 0xF7;   //R30[3]=0
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            //Lo buffer dc=highest
            R836_I2C[CUR_FE_ID].RegAddr = 0x07;
            R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0x9F) | 0x60;   //R7[6:5]=11
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

            //must put after if(RF<300), or TF_mode overridded!!
            if (R836_Chip == R836) {
                if ((R836_INFO.RF_KHz >= 782000) && (R836_INFO.RF_KHz <= 790000)) {
                    //force sharp mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] | 0x20);  //[5]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //filter +3dB
                    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
                    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0xF7) | 0x08;   //R30[3]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    //Lo buffer dc=lowest
                    R836_I2C[CUR_FE_ID].RegAddr = 0x07;
                    R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0x9F) | 0x00;   //R7[6:5]=00
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }

            }
            break;

        case R836_ATSC:
        case R836_ATSC_IF_5M:
            if (R836_Chip == R836_R) {
                if ((R836_INFO.RF_KHz >= 685000) && (R836_INFO.RF_KHz < 700000)) {
                    //force plain mode
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] | 0x80);  //[7]=1
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                } else {
                    //TF Auto
                    R836_I2C[CUR_FE_ID].RegAddr = 0x03;
                    R836_Array[CUR_FE_ID][3] = (R836_Array[CUR_FE_ID][3] & 0x7F);  //[7]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][3];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

                    R836_I2C[CUR_FE_ID].RegAddr = 0x02;
                    R836_Array[CUR_FE_ID][2] = (R836_Array[CUR_FE_ID][2] & 0xDF);  //[5]=0
                    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
                    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
                }
            }

            break;
        default:
            break;
        } //end switch
    }
    return R836_RT_Success;
}




R836_ErrCode R836_SetPllData(R836_Set_Info R836_INFO) {
    if (R836_Initial_done_flag[CUR_FE_ID] == R836_FALSE) {
        R836_Init();
    }

    if (R836_SetStandard(R836_INFO.R836_Standard) != R836_RT_Success) return R836_RT_Fail;

    if (R836_SetFrequency(R836_INFO) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

R836_ErrCode R836_SetPllData_AutoSearch(R836_Set_Info R836_INFO) {
    UINT8 u1LpfCode, u1HpfCode;

    if (R836_Initial_done_flag[CUR_FE_ID] == R836_FALSE) {
        R836_Init();
    }

    if (R836_SetStandard(R836_INFO.R836_Standard) != R836_RT_Success) return R836_RT_Fail;

    if (R836_SetFrequency(R836_INFO) != R836_RT_Success) return R836_RT_Fail;

    // Set Filter Comp 0
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = (R836_Array[CUR_FE_ID][30] & 0x9F) | 0x00;  //R30[6:5]
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LPF/HPF wider
    if (Sys_Info1[CUR_FE_ID].FILT_EXT_ENA == 0x10) {  //(%)
        if (R836_Fil_Cal_code[CUR_FE_ID][R836_INFO.R836_Standard] < 4)  u1LpfCode = 2;
        else u1LpfCode = R836_Fil_Cal_code[CUR_FE_ID][R836_INFO.R836_Standard] - 2;

        u1HpfCode = Sys_Info1[CUR_FE_ID].HPF_COR;
    } else {
        if (R836_Fil_Cal_code[CUR_FE_ID][R836_INFO.R836_Standard] < 2) u1LpfCode = 0;
        else u1LpfCode = R836_Fil_Cal_code[CUR_FE_ID][R836_INFO.R836_Standard] - 2;

        if (Sys_Info1[CUR_FE_ID].HPF_COR > 14)  u1HpfCode = 15;
        else u1HpfCode = Sys_Info1[CUR_FE_ID].HPF_COR + 1;
    }
    //Set LPF
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | u1LpfCode;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Set HPF
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0xF0) | u1HpfCode;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}


R836_ErrCode R836_Standby(R836_LoopThrough_Type R836_LoopSwitch) {
    UINT8 i;

    for (i = 0; i < R836_REG_NUM; i++) {
        R836_SBY[CUR_FE_ID][i] = R836_Array[CUR_FE_ID][i];
    }

    //set LT switch
    if (R836_LoopSwitch == R836_LT_ON) {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] & 0xDF);   //LT power on;
        R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] & 0x7F);       //LNA on
        R836_Array[CUR_FE_ID][29] = R836_Array[CUR_FE_ID][29] & 0xF7;      //LNA det on
    } else {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] | 0x20);      //LT power off;
        R836_Array[CUR_FE_ID][6] = (R836_Array[CUR_FE_ID][6] | 0x80);         //LNA off
        R836_Array[CUR_FE_ID][29] = R836_Array[CUR_FE_ID][29] | 0x08;        //LNA det off
    }

    R836_I2C[CUR_FE_ID].RegAddr = 0x17;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][23];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    R836_I2C[CUR_FE_ID].RegAddr = 0x06;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //RF, Nrb Det PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x1D;
    R836_Array[CUR_FE_ID][29] = R836_Array[CUR_FE_ID][29] | 0x05;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][29];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LNA current = lowest, R6[1:0]=11
    R836_I2C[CUR_FE_ID].RegAddr = 0x06;
    R836_Array[CUR_FE_ID][6] = R836_Array[CUR_FE_ID][6] | 0x03;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][6];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    //NAT PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x1E;
    R836_Array[CUR_FE_ID][30] = R836_Array[CUR_FE_ID][30] | 0x80;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][30];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Mixer & Mixer Buffer PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x04;
    R836_Array[CUR_FE_ID][4] = R836_Array[CUR_FE_ID][4] | 0x48;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][4];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    if (R836_Chip == R836_R) {
        //Xtal PW off
        R836_I2C[CUR_FE_ID].RegAddr = 0x02;
        R836_Array[CUR_FE_ID][2] = R836_Array[CUR_FE_ID][2] | 0x10;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][2];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else {
        //Mixer Amp PW off
        R836_I2C[CUR_FE_ID].RegAddr = 0x08;
        R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] | 0x80;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][8];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }

    //Polyphase/Amp PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x09;
    R836_Array[CUR_FE_ID][9] = R836_Array[CUR_FE_ID][9] | 0x80;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][9];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Filter/VGA PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = R836_Array[CUR_FE_ID][10] | 0x80;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //All/AGC, ADC PW off
    R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = R836_Array[CUR_FE_ID][12] | 0xC0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //PLL LDO A off
    R836_I2C[CUR_FE_ID].RegAddr = 0x11;
    R836_Array[CUR_FE_ID][17] = R836_Array[CUR_FE_ID][17] | 0xC0;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][17];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //PLL DLDO 1& 2 off
    R836_I2C[CUR_FE_ID].RegAddr = 0x17;
    R836_Array[CUR_FE_ID][23] = R836_Array[CUR_FE_ID][23] | 0xD8;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][23];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //Ping PLL off
    R836_I2C[CUR_FE_ID].RegAddr = 0x18;
    R836_Array[CUR_FE_ID][24] = R836_Array[CUR_FE_ID][24] | 0x10;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][24];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    //LPF bypass
    R836_I2C[CUR_FE_ID].RegAddr = 0x01;
    R836_Array[CUR_FE_ID][1] = R836_Array[CUR_FE_ID][1] & 0xFB;  //R1[2]=0
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][1];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;


    return R836_RT_Success;
}

//-----------------------------------------------------------------------//
//  This function is used to wake up tuner from Standby mode   //
//-----------------------------------------------------------------------//
R836_ErrCode R836_WakeUp(void) {
    UINT8 i;

    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = R836_REG_NUM;
    for (i = 0; i < R836_REG_NUM; i++) {
        R836_I2C_Len[CUR_FE_ID].Data[i] = R836_SBY[CUR_FE_ID][i];
        R836_Array[CUR_FE_ID][i] = R836_SBY[CUR_FE_ID][i];
    }
    if (R836_I2C_Write_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}
R836_ErrCode R836_GetRfGain(R836_RF_Gain_Info *pR836_rf_gain) {
    UINT16 acc_lna_gain[25] = { 0, 12, 23, 46, 66, 86, 103, 120, 136, 154,              //0~9
        173, 184, 196, 217, 233, 245, 254, 267, 278, 289,  //10~19
        300, 311, 321, 332, 332         //20~23
    };

    UINT16 acc_rfbuf_gain;

    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = 5;
    if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
        R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
    }

    pR836_rf_gain->RF_gain1 = (R836_I2C_Len[CUR_FE_ID].Data[3] & 0x1F);            //lna
    pR836_rf_gain->RF_gain2 = ((R836_I2C_Len[CUR_FE_ID].Data[4] & 0xF0) >> 4);  //rf
    pR836_rf_gain->RF_gain3 = (R836_I2C_Len[CUR_FE_ID].Data[4] & 0x0F);             //mixer

    if (R836_Chip == R836_R)  {
        if (pR836_rf_gain->RF_gain1 > 24) pR836_rf_gain->RF_gain1 = 24;  //LNA gain max is mid band:24, others 23
    } else {
        if (pR836_rf_gain->RF_gain1 > 22) pR836_rf_gain->RF_gain1 = 22;  //LNA gain max is 22
    }

    if (pR836_rf_gain->RF_gain3 > 10) pR836_rf_gain->RF_gain3 = 10;  //MixerAmp gain max is 10

    if (pR836_rf_gain->RF_gain2 < 14) acc_rfbuf_gain = pR836_rf_gain->RF_gain2 * 12;
    else if (pR836_rf_gain->RF_gain2 == 14) acc_rfbuf_gain = 163; //13*12+7
    else  //15
        acc_rfbuf_gain = 170; //13*12+14

    pR836_rf_gain->RF_gain_comb = (acc_lna_gain[pR836_rf_gain->RF_gain1] + acc_rfbuf_gain + pR836_rf_gain->RF_gain3 * 12);

    return R836_RT_Success;
}





R836_ErrCode R836_RfGainMode(R836_RF_Gain_TYPE R836_RfGainType) {
    UINT8 MixerGain = 0;
    UINT8 RfGain = 0;
    UINT8 LnaGain = 0;

    if (R836_RfGainType == R836_RF_MANUAL) {
        R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
        R836_I2C_Len[CUR_FE_ID].Len = 5;
        if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
            R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
        }

        MixerGain = (R836_I2C_Len[CUR_FE_ID].Data[4] & 0x0F);
        RfGain = ((R836_I2C_Len[CUR_FE_ID].Data[4] & 0xF0) >> 4);
        LnaGain = (R836_I2C_Len[CUR_FE_ID].Data[3] & 0x1F);

        //LNA auto off
        if (R836_Chip == R836_R) {
            R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
            R836_Array[CUR_FE_ID][15] = R836_Array[CUR_FE_ID][15] & 0xF7;
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
        }
        R836_I2C[CUR_FE_ID].RegAddr = 0x05;
        R836_Array[CUR_FE_ID][5] = R836_Array[CUR_FE_ID][5] | 0x80;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Mixer buffer off
        R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
        R836_Array[CUR_FE_ID][26] = R836_Array[CUR_FE_ID][26] | 0x10;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Mixer auto off
        R836_I2C[CUR_FE_ID].RegAddr = 0x07;
        R836_Array[CUR_FE_ID][7] = R836_Array[CUR_FE_ID][7] & 0xEF;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;



        //set LNA gain
        R836_I2C[CUR_FE_ID].RegAddr = 0x05;
        R836_Array[CUR_FE_ID][5] = (R836_Array[CUR_FE_ID][5] & 0xE0) | LnaGain;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //set Mixer Buffer gain
        R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
        R836_Array[CUR_FE_ID][26] = (R836_Array[CUR_FE_ID][26] & 0xF0) | RfGain;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //set Mixer gain
        R836_I2C[CUR_FE_ID].RegAddr = 0x07;
        R836_Array[CUR_FE_ID][7] = (R836_Array[CUR_FE_ID][7] & 0xF0) | MixerGain;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else {
        //LNA auto on
        if (R836_Chip == R836_R) {
            R836_I2C[CUR_FE_ID].RegAddr = 0x0F;
            R836_Array[CUR_FE_ID][15] = R836_Array[CUR_FE_ID][15] | 0x08;
            R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][15];
            if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
        }
        R836_I2C[CUR_FE_ID].RegAddr = 0x05;
        R836_Array[CUR_FE_ID][5] = R836_Array[CUR_FE_ID][5] & 0x7F;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][5];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Mixer buffer on
        R836_I2C[CUR_FE_ID].RegAddr = 0x1A;
        R836_Array[CUR_FE_ID][26] = R836_Array[CUR_FE_ID][26] & 0xEF;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][26];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

        //Mixer auto on
        R836_I2C[CUR_FE_ID].RegAddr = 0x07;
        R836_Array[CUR_FE_ID][7] = R836_Array[CUR_FE_ID][7] | 0x10;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][7];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    }

    return R836_RT_Success;
}

//--------- Set IC_Internal_cap------------------------------------//
//   Xtal loading match formula:
//   Xtal_cap_load*2 = IC_Internal_cap + External_cap
//   (default is for Xtal 16pF load)
//--------------------------------------------------------------------//
R836_ErrCode R836_SetXtalIntCap(R836_Xtal_Cap_TYPE R836_XtalCapType) {
    //Set internal Xtal cap
    if (R836_XtalCapType == R836_XTAL_CAP_LARGE)  //for Xtal CL >16pF
        R836_Array[CUR_FE_ID][19] = R836_Array[CUR_FE_ID][19] & 0xDF;
    else       //for Xtal CL < 16pF
        R836_Array[CUR_FE_ID][19] = R836_Array[CUR_FE_ID][19] | 0x20;

    R836_I2C[CUR_FE_ID].RegAddr = 0x13;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][19];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

//--------- IF VGA mode control---------------------------------------------------------------//
//   1st input parameter (a) R836_VgaModeType
//   - VGA_AUTO: VGA controlled by chip self
//   - VGA_MANUAL: Manual mode
//
//   2nd input parameter (b) u1ManualCode
//   - 0(smallest gain)~15(largest gain), only used in VGA_MANUAL mode
//--------------------------------------------------------------------------------------------------//
R836_ErrCode R836_VgaCtrl(R836_Vga_Mode_TYPE R836_VgaModeType, UINT8 u1ManualCode) {

    if (R836_VgaModeType == R836_VGA_MANUAL) {
        //VGA auto off
        R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
        R836_Array[CUR_FE_ID][12] = R836_Array[CUR_FE_ID][12] | 0x10;
        R836_Array[CUR_FE_ID][12] = (R836_Array[CUR_FE_ID][12] & 0xF0) | u1ManualCode;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;
    } else {
        //VGA auto on
        R836_I2C[CUR_FE_ID].RegAddr = 0x0C;
        R836_Array[CUR_FE_ID][12] = R836_Array[CUR_FE_ID][12] & 0xEF;
        R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][12];
        if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    }

    return R836_RT_Success;
}
//------------------------------------------------------------------//
//  R836_PLL_Lock( ): Read PLL lock status (R3[6])        //
//  Return: 1: PLL lock                                                    //
//          0: PLL unlock                                                //
//------------------------------------------------------------------//
UINT8 R836_PLL_Lock(void) {
    UINT8 fg_lock = 0;

    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = 3;
    if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
        R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
    }

    if ((R836_I2C_Len[CUR_FE_ID].Data[2] & 0x40) == 0x00) 		fg_lock = 0;
    else fg_lock = 1;

    return fg_lock;
}

//------------------------------------------------------------------//
//  R836_SetIfFreq( ): Update tuner IF parameter               //
//  Input para1: desired IF output freq                               //
//  Input para2: RF freq                                                   //
//  Input para3: TV system number                                   //
//------------------------------------------------------------------//
R836_ErrCode R836_SetIfFreq(UINT16 IF_KHz, UINT32 RF_KHz, R836_Standard_Type u1SystemStd) {
    R836_Sys_Info_Type     Sys_Info_temp;
    R836_Set_Info     R836_Info;

    //Sys_Info1[CUR_FE_ID].IF_KHz = IF_KHz;

    R836_Info.R836_ClkOutMode = R836_CLK_OUT_OFF;
    R836_Info.R836_IfAgc_Select = R836_IF_AGC1;
    R836_Info.R836_LT = R836_LT_OFF;
    R836_Info.R836_Standard = u1SystemStd;

    Sys_Info_temp = R836_Sys_Sel(u1SystemStd);
    R836_Info.RF_KHz = RF_KHz + IF_KHz - Sys_Info_temp.IF_KHz;

    R836_SetFrequency(R836_Info);

    return R836_RT_Success;
}

//------------------------------------------------------------------------------- //
//  R836_SetLpfBw( ): Set LPF coarse tune parameter: LPF_BW         //
//  cover range of LPF_BW is:                                                          //
//		0: 7.60M~11.30MHz                                                              //
//		1: 6.45M~ 9.00MHz                                                               //
//		2: 5.60M~ 7.45MHz                                                                //
//--------------------------------------------------------------------------------//
R836_ErrCode R836_SetLpfBw(UINT8 LPF_BW)  {
    UINT8 u1LpfBw;

    if (LPF_BW == 0) u1LpfBw = 0x00;     //8M
    else if (LPF_BW == 1) u1LpfBw = 0x40;     //7M
    else u1LpfBw = 0x60;     //6M

    // Set LPF coarse BW, R11[6:5]
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x9F) | u1LpfBw;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

//------------------------------------------------------------------------------- //
//  R836_SetLpfOffset( ): Set LPF fine tune parameter: LPF_Offset     //
//  range: 0x00~0x0F    (R10[3:0])                                                    //
//  15 is narrowest; 0 is widest                                                           //
//--------------------------------------------------------------------------------//
R836_ErrCode R836_SetLpfOffset(UINT8 LPF_Offset)  {
    //Set LPF fine tune parameter
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | LPF_Offset;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

//---------------------------------------------------------------------//
//  R836_SetHpfOffset( ): Set HPF parameter: HPF_Offset     //
//  range is: 0x00~0x0F    (R11[3:0])                                    //
//  0 is narrowest; 15 is widest                                              //
//	0: 4.80M		4: 2.25M		8: 1.45M		12: 0.67M			//
//	1: 2.97M		5: 2.00M		9: 1.15M		13: 0.54M			//
//	2: 2.65M		6: 1.78M		10: 0.90M		14: 0.41M			//
//	3: 2.50M		7: 1.67M		11: 0.79M		15: 0.33M			//
//---------------------------------------------------------------------//
R836_ErrCode R836_SetHpfOffset(UINT8 HPF_Offset)  {

    //Set HPF
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0xF0) | HPF_Offset;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

//------------------------------------------------------------------//
//  R836_SetIfLpf( ): Set LPF                                          //
//  Input parameter: LPF_Cor_Freq    (unit: KHz)              //
//------------------------------------------------------------------//
R836_ErrCode R836_SetIfLpf(UINT32 LPF_Cor_Freq) {
    UINT8     u1FilterCode;

    u1FilterCode = R836_Filt_Cal_ADC(LPF_Cor_Freq, 0x40, 8);

    // Set LPF fine code
    R836_I2C[CUR_FE_ID].RegAddr = 0x0A;
    R836_Array[CUR_FE_ID][10] = (R836_Array[CUR_FE_ID][10] & 0xF0) | u1FilterCode;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][10];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    // Set LPF coarse BW
    R836_I2C[CUR_FE_ID].RegAddr = 0x0B;
    R836_Array[CUR_FE_ID][11] = (R836_Array[CUR_FE_ID][11] & 0x9F) | R836_Bandwidth[CUR_FE_ID];
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][11];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

//------------------------------------------------------------------------------- //
//  R836_SetLnaTop( ): Set LNA target                                             //
//  range of LNA_Top is 0~7 (R27[2:0])                                            //
//	0 is max; 7 is min                                                                        //
//--------------------------------------------------------------------------------//
R836_ErrCode R836_SetLnaTop(UINT8 LNA_Top) {
    R836_I2C[CUR_FE_ID].RegAddr = 0x1B;
    R836_Array[CUR_FE_ID][27] = (R836_Array[CUR_FE_ID][27] & 0xF8) | LNA_Top;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][27];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}
//----------------------------------------------------------------------//
//  R836_GetRfRssi( ): Get RF RSSI                                      //
//  1st parameter: input RF Freq    (KHz)                                //
//  2nd parameter: input Standard                                           //
//  3rd parameter: output signal level (dBm*1000)                    //
//  4th parameter: output RF max gain indicator (1:max gain)    //
//-----------------------------------------------------------------------//
R836_ErrCode R836_GetRfRssi(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RfLevelDbm, UINT8 *fgRfMaxGain) {
    UINT8  bRfFlag, bPulseFlag;
    UINT8  u1TF_Mode1, u1TF_Mode2;
    UINT8  u1Gain1, u1Gain2, u1Gain3;
    UINT16  acc_lna_gain;
    UINT16  acc_rfbuf_gain;
    UINT16  rf_total_gain;
    UINT16  u2PulseComp;
    UINT8   u1FreqIndex;
    UINT16  u2FreqFactor;
    INT32     rf_rssi;
    INT32    fine_tune = 0;    //for find tune

    R836_I2C_Len[CUR_FE_ID].RegAddr = 0x00;
    R836_I2C_Len[CUR_FE_ID].Len = 5;
    if (R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]) != R836_RT_Success) {
        R836_I2C_Read_Len(&R836_I2C_Len[CUR_FE_ID]);
    }
    u1Gain1 = (R836_I2C_Len[CUR_FE_ID].Data[3] & 0x1F);            //lna
    u1Gain2 = ((R836_I2C_Len[CUR_FE_ID].Data[4] & 0xF0) >> 4);  //rf
    u1Gain3 = (R836_I2C_Len[CUR_FE_ID].Data[4] & 0x0F);             //mixer
    bRfFlag = ((R836_I2C_Len[CUR_FE_ID].Data[1] & 0x80) >> 7);
    bPulseFlag = ((R836_I2C_Len[CUR_FE_ID].Data[1] & 0x40) >> 6);
    u1TF_Mode1 = (R836_Array[CUR_FE_ID][3] & 0x80) >> 7;          //R3[7], 0:auto    1:manuel
    u1TF_Mode2 = (R836_Array[CUR_FE_ID][2] & 0x20) >> 5;          //R2[5], 0:plain   1:sharp

    //Limit LNA, MixerAmp max gain
    if (u1Gain3 > 10) u1Gain3 = 10;

    if (R836_Chip == R836_R)  {
        if (u1Gain1 > 24) u1Gain1 = 24;

        //max gain indicator
        if ((u1Gain1 == 24) && (u1Gain2 == 15) && (u1Gain3 == 10))  *fgRfMaxGain = 1;
        else *fgRfMaxGain = 0;
    } else {
        if (u1Gain1 > 22) u1Gain1 = 22;

        //max gain indicator
        if ((u1Gain1 == 22) && (u1Gain2 == 15) && (u1Gain3 == 10))  *fgRfMaxGain = 1;
        else *fgRfMaxGain = 0;
    }

    //Select LNA freq table
    if (RF_Freq_Khz < 350000) {   //<350M
        u1FreqIndex = 0;
        u2FreqFactor = 20;
    } else if ((RF_Freq_Khz >= 350000) && (RF_Freq_Khz < 515000)) {   //350~515M
        u1FreqIndex = 1;
        u2FreqFactor = 130;
    } else if ((RF_Freq_Khz >= 515000) && (RF_Freq_Khz < 615000)) {   //515~615M
        u1FreqIndex = 2;
        u2FreqFactor = 120;
    } else if ((RF_Freq_Khz >= 615000) && (RF_Freq_Khz < 705000)) {   //615~705M
        u1FreqIndex = 3;
        u2FreqFactor = 110;
    } else {    // >=705
        u1FreqIndex = 4;
        u2FreqFactor = 80;
    }

    //Rf Buf Gain Table
    if (u1Gain2 < 14) acc_rfbuf_gain = u1Gain2 * 12;
    else if (u1Gain2 == 14) acc_rfbuf_gain = 163; //13*12+7
    else  //15
        acc_rfbuf_gain = 170; //13*12+14

    //LNA Gain
    if ((bRfFlag == 1 && u1TF_Mode1 == 0) || (u1TF_Mode1 & u1TF_Mode2))   //Sharp
        acc_lna_gain = R836_Lna_Sharp_Acc_Gain[u1FreqIndex][u1Gain1];
    else acc_lna_gain = R836_Lna_Plain_Acc_Gain[u1FreqIndex][u1Gain1];

    //Pulse Flag
    if (bPulseFlag == 1) {
        if ((u1Gain1 >= 17) && (u1Gain2 <= 21)) u2PulseComp = R836_Lna_Pulse_Comp[u1FreqIndex][0];
        else if (u1Gain1 == 22) u2PulseComp = R836_Lna_Pulse_Comp[u1FreqIndex][1];
        else if (u1Gain1 == 23) u2PulseComp = R836_Lna_Pulse_Comp[u1FreqIndex][2];
        else if (u1Gain1 == 24) u2PulseComp = R836_Lna_Pulse_Comp[u1FreqIndex][3];
        else u2PulseComp = 0;
    } else u2PulseComp = 0;

    acc_lna_gain = acc_lna_gain + u2PulseComp;

    //Add Rf Buf and Mixer Gain
    rf_total_gain = acc_lna_gain + acc_rfbuf_gain + u1Gain3 * 12;

    rf_rssi = fine_tune - (INT32)(rf_total_gain - u2FreqFactor);

    *RfLevelDbm = rf_rssi * 100;

    return R836_RT_Success;
}

//----------------------------------------------------------------------//
//  R836_GetIfRssi( ): Get IF VGA GAIN                               //
//  1st parameter: return IF VGA Gain     (dB*100)                   //
//-----------------------------------------------------------------------//
R836_ErrCode R836_GetIfRssi(INT32 *VgaGain) {
    UINT8   adc_read;
    R836_I2C_TYPE          Dlg_I2C;
    R836_I2C_LEN_TYPE Dlg_I2C_Len;
    INT32   vga_table[64] = {                        //*100
        0, 0, 0, 0, 0, 0, 10, 10, 10, 10,   //0~9
        30, 50, 60, 100, 150, 300, 410, 520, 650, 780,   //10~19
        1030, 1260, 1350, 1440, 1520, 1600, 1670, 1750, 1900, 2090,   //20~29
        2180, 2350, 2450, 2640, 2790, 2940, 3100, 3270, 3430, 3550,   //30~39
        3670, 3790, 3870, 3950, 4030, 4110, 4150, 4190, 4220, 4250,   //40~49
        4300, 4350, 4400, 4440, 4470, 4500, 4520, 4540, 4560, 4580,   //50~59
        4600, 4610, 4610, 4620              //60~63
    };

    //enable IF_AGC read, R8[7]=1
    Dlg_I2C.RegAddr = 0x08;
    R836_Array[CUR_FE_ID][8] = R836_Array[CUR_FE_ID][8] | 0x80;
    Dlg_I2C.Data = R836_Array[CUR_FE_ID][8];
    if (R836_I2C_Write(&Dlg_I2C) != R836_RT_Success) return R836_RT_Fail;

    //ADC power on, R12[7]=0
    Dlg_I2C.RegAddr = 0x0C;
    R836_Array[CUR_FE_ID][12] = R836_Array[CUR_FE_ID][12] & 0x7F;
    Dlg_I2C.Data = R836_Array[CUR_FE_ID][12];
    if (R836_I2C_Write(&Dlg_I2C) != R836_RT_Success) return R836_RT_Fail;

    //read adc value
    Dlg_I2C_Len.RegAddr = 0x00;
    Dlg_I2C_Len.Len = 2;
    if (R836_I2C_Read_Len(&Dlg_I2C_Len) != R836_RT_Success) { // read data length
        R836_I2C_Read_Len(&Dlg_I2C_Len);
    }
    adc_read = (Dlg_I2C_Len.Data[1] & 0x3F);

    *VgaGain = vga_table[adc_read];

    return R836_RT_Success;
}

//----------------------------------------------------------------------//
//  R836_GetRfRssi( ): Get RF RSSI                                      //
//  1st parameter: input RF Freq    (KHz)                                //
//  2nd parameter: input Standard                                           //
//  3rd parameter: return signal level indicator (dBm)               //
//-----------------------------------------------------------------------//
R836_ErrCode R836_GetTotalRssi(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RssiDbm) {
    INT32   rf_rssi;
    INT32   if_rssi;
    INT32   rem, total_rssi;
    INT32   ssi_offset = 0;   //need to fine tune by platform
    INT32   total_rssi_dbm;
    UINT8  rf_max_gain_flag;

    R836_GetRfRssi(RF_Freq_Khz, RT_Standard, &rf_rssi, &rf_max_gain_flag);

    if (R836_Chip == R836_R) R836_GetIfRssi(&if_rssi);  //vga gain
    else if_rssi = 0;

    total_rssi = rf_rssi - (if_rssi * 10);
    rem = total_rssi - (total_rssi / 1000) * 1000; //for rounding
    if ((rem > -500) && (rem < 500)) total_rssi_dbm = (total_rssi / 1000);
    else if (rem <= -500) total_rssi_dbm = (total_rssi / 1000) - 1;
    else total_rssi_dbm = (total_rssi / 1000) + 1;

    //for different platform, need to fine tune offset value
    *RssiDbm = total_rssi_dbm + ssi_offset;

    return R836_RT_Success;
}

R836_ErrCode R836_GetTotalRssiX1000(UINT32 RF_Freq_Khz, R836_Standard_Type RT_Standard, INT32 *RssiDbmX1000) {
    INT32   rf_rssi;
    INT32   if_rssi;
    INT32   total_rssi;
    INT32   ssi_offset = 0;   //need to fine tune by platform
    UINT8  rf_max_gain_flag;

    R836_GetRfRssi(RF_Freq_Khz, RT_Standard, &rf_rssi, &rf_max_gain_flag);

    if (R836_Chip == R836_R) R836_GetIfRssi(&if_rssi);  //vga gain
    else if_rssi = 0;

    total_rssi = rf_rssi - (if_rssi * 10);

    //for different platform, need to fine tune offset value
    *RssiDbmX1000 = total_rssi + ssi_offset;

    return R836_RT_Success;
}

R836_ErrCode R836_Loopthrough(int bEnable) {
    //set LT switch
    if (bEnable) {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] & 0xDF);   //LT power on;
    } else {
        R836_Array[CUR_FE_ID][23] = (R836_Array[CUR_FE_ID][23] | 0x20);      //LT power off;
    }

    R836_bLoopthrough[CUR_FE_ID] = bEnable;

    R836_I2C[CUR_FE_ID].RegAddr = 0x17;
    R836_I2C[CUR_FE_ID].Data = R836_Array[CUR_FE_ID][23];
    if (R836_I2C_Write(&R836_I2C[CUR_FE_ID]) != R836_RT_Success) return R836_RT_Fail;

    return R836_RT_Success;
}

