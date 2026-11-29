#ifndef _AVL6762_H_
#define _AVL6762_H_

#include <linux/version.h>
#include <linux/platform_device.h>
#include <linux/amlogic/pm.h>
#include <linux/dvb/frontend.h>
#include <linux/dvb/aml_fe_ext.h>
#include <media/dvb_frontend.h>
#include <linux/printk.h>
#include "aml_dvb.h"

#include "src/user_defined_function.h"
#include "src/AVL_Demod_CommonInternal.h"

struct avl6762_fe_config {
	int   i2c_id;
	int   reset_pin;
	int   demod_addr;
	int   tuner_addr;
	void  *i2c_adapter;
};

struct avl6762_state {
	struct avl6762_fe_config config;
	struct i2c_adapter *i2c;
	u32                 freq;
	enum fe_modulation  mode;
	u32                 symbol_rate;
	struct dvb_frontend fe;
};

/*! Parameter Structure */
typedef struct {
	AVL_uint32	freq;     //!<RF Frequency
	AVL_uint16	bw;       //!<Band width
	AVL_int32	plp_id;
	AVL_int32	symbol_rate;
	enum fe_delivery_system	delivery_system;
	enum fe_modulation	modulation;
	int bJ83B;
} AVL6762_PARAMETER_t;

typedef enum {
	ANT_STATUS_OFF,
	ANT_STATUS_ON,
	ANT_STATUS_FLOAT,
	ANT_STATUS_OVERLOAD,
} ANT_STATUS_T;

typedef struct {
	int initflag;
	int bSuspend;
	int id;
	int bSerialMode;

	enum fe_sec_voltage cur_ant_voltage;
	int signalcheckCount;
	unsigned int cur_freq;

	AVL6762_PARAMETER_t avl6762_param;

	struct platform_device *pdev;
	struct dvb_adapter *dvb_adapter;
	struct dvb_frontend fe;
	struct i2c_adapter *i2c_adap;
	unsigned char i2c_addr;

	int tuner_type;
	int pinAntPower;
	int vAntPowerOn;
	bool ant_power_requested;

	int pinReset;
	int vReset;
	bool reset_requested;

	int ts;
	int tsDriveMode;
	int sub_sys;

	enum fe_delivery_system tunedSystem;
#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	struct early_suspend stEarly;
#endif
} AVLFE_CTRL_T;

extern AVLFE_CTRL_T *avlfe_get_cur_dev(unsigned short usSlaveAddr);

extern int AVL_Check_LockStatus(int uiChipNo, AVL_uchar *pLockFlag);
extern AVL_ErrorCode AVL_LockChannel_ISDBT(int uiChipNo, AVL_uint32 Freq_Khz, AVL_uint16 BandWidth_Khz);
extern AVL_ErrorCode AVL_LockChannel_DVBC(int uiChipNo, AVL_uint32 Freq_Khz, AVL_int32 symbol_rate, int bJ83B, enum fe_modulation modulation);
extern AVL_ErrorCode AVL_LockChannel_T(int uiChipNo, AVL_uint32 Freq_Khz, AVL_uint16 BandWidth_Khz, AVL_int32 DVBT_layer_info);
extern AVL_ErrorCode AVL_LockChannel_T2(int uiChipNo, AVL_uint32 Freq_Khz, AVL_uint16 BandWidth_Khz, AVL_uchar T2_Profile, AVL_int32 PLP_ID);
extern void AVL_Check_LockStatusNodelay(int uiChipNo, AVL_uchar *pLockFlag, AVL_DemodMode eStartupMode);
extern AVL_ErrorCode AVL6762_Init(void *pDev, AVL_DemodMode eStartupMode, int uiChipNo);
extern AVL_ErrorCode AVL6762_get_dataPLPs(int uiChipNo, AVL_uint32 Freq_Khz, AVL_uint16 BandWidth_Khz, AVL_uchar *paPLPIds, AVL_uchar *pnum_plp);
extern AVL_ErrorCode get_SQI_info(int uiChipNo, unsigned short *pSQI);
extern AVL_ErrorCode get_SSI_info(int uiChipNo, unsigned short *pStrength);
extern AVL_ErrorCode AVL6762_SetTunerPowerMode(int uiChipNo, int mode);
extern AVL_ErrorCode AVL6762_Switch_Loopthrough(int uiChipNo, int bEnableLoogthrough);

#endif
