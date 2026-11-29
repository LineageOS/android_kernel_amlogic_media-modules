#define USE_EARLY_POWEROFF_FRONTEND
/*****************************************************************
**
**  Copyright (C) . Sen5
**  All rights reserved
**        Filename : AVL6762.c
**
**  comment:
**        Driver for AVL6762 demodulator
**  author :
**	    kengwayd.Dong
**  version :
**	    v1.0	 2017.8.9
*****************************************************************/
/*
    Driver for AVL6762 demodulator
*/

#define pr_dbg_dev(fmt, ...) pr_info("AVL6762: dev:%d " fmt "\n", pCtrl->id, ## __VA_ARGS__)
#define pr_dbg(fmt, ...)     pr_info("AVL6762: " fmt "\n", ## __VA_ARGS__)
#define pr_error(fmt, args...) pr_err("DVB: " fmt, ## args)

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/delay.h>
#include <linux/jiffies.h>
#include <linux/slab.h>
#include <linux/platform_device.h>
#include <linux/i2c.h>
#include <linux/gpio.h>
#include <linux/kthread.h>
#include <linux/uaccess.h>
#include <linux/compat.h>
#include <linux/of.h>
#include <linux/of_gpio.h>

#include <linux/amlogic/aml_gpio_consumer.h>
#include "avlfrontend_dvbt2.h"
#include "src/AVL_Demod.h"

#define AVL6762_DEFAULT_I2C_ADDR 0x14
#define AVL6762_DEFAULT_TUNER_TYPE 0x34

static DEFINE_MUTEX(gMxL251_mutex);

static int AVL6762_fe_enter_mode(AVLFE_CTRL_T *pCtrl, int mode);

MODULE_PARM_DESC(signalcheckTMO, "signal check counter");
static int signalcheckTMO;
module_param(signalcheckTMO, int, 0644);

static int AVL6762_Reset(AVLFE_CTRL_T *pCtrl)
{
	if (!gpio_is_valid(pCtrl->pinReset))
		return 0;

	gpio_direction_output(pCtrl->pinReset, pCtrl->vReset);
	msleep(20);
	gpio_direction_output(pCtrl->pinReset, !pCtrl->vReset);
	msleep(100);

	return 0;
}

static int AVL6762_Set_Voltage(struct dvb_frontend *fe, enum fe_sec_voltage voltage)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg_dev("AVL6762 uninit/suspend");
		return -1;
	}

	pCtrl->cur_ant_voltage = voltage;
	if (!gpio_is_valid(pCtrl->pinAntPower))
		return 0;

	if (voltage == SEC_VOLTAGE_OFF)
		gpio_direction_output(pCtrl->pinAntPower, !pCtrl->vAntPowerOn);
	else
		gpio_direction_output(pCtrl->pinAntPower, pCtrl->vAntPowerOn);

	return 0;
}

static int AVL6762_GETLockStatus(AVLFE_CTRL_T *pCtrl)
{
	AVL_uchar nLockFlag = 0;

	switch (pCtrl->avl6762_param.delivery_system) {
	case SYS_DVBC_ANNEX_A:
	case SYS_DVBC_ANNEX_B:
		AVL_Check_LockStatusNodelay(pCtrl->id, &nLockFlag, AVL_DVBC);
		break;

	case SYS_DVBT:
	case SYS_DVBT2:
		AVL_Check_LockStatusNodelay(pCtrl->id, &nLockFlag, AVL_DVBTX);
		break;

	default:
		break;
	}

	return nLockFlag;
}

static int AVL6762_Read_Status(struct dvb_frontend *fe, enum fe_status *status)
{
	unsigned char s = 0;
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;

	*status = FE_TIMEDOUT;
	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg_dev("avl6762 uninit/suspend");
		return 0;
	}
	mutex_lock(&gMxL251_mutex);
	s = AVL6762_GETLockStatus(pCtrl);

	switch (s) {
	case 1:
		*status = FE_HAS_LOCK | FE_HAS_SIGNAL | FE_HAS_CARRIER | FE_HAS_VITERBI | FE_HAS_SYNC;
		break;
	case 2:
		*status = FE_HAS_CARRIER;
		break;
	default:
		*status = FE_TIMEDOUT;
		break;
	}

	if (signalcheckTMO) {
		if (++pCtrl->signalcheckCount > signalcheckTMO) {
			u16 strength = 0;
			u32 snr_dbx100 = 0;
			u32 per_1e9 = 0;

			pCtrl->signalcheckCount = 0;
			get_SSI_info(pCtrl->id, &strength);
			AVL_Demod_GetSNR(&snr_dbx100, pCtrl->id);
			if (s)
				AVL_Demod_GetPER(&per_1e9, pCtrl->id);
			pr_dbg_dev("strength=%d\tsnr_dbx100=%d\tper_1e9=%d",
				   strength, snr_dbx100, per_1e9);
		}
	}
	mutex_unlock(&gMxL251_mutex);
	return 0;
}

static int AVL6762_Read_Signal_Strength(struct dvb_frontend *fe, u16 *strength)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	int rc;

	*strength = 0;
	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg_dev("avl6762 uninit/suspend");
		return 0;
	}
	mutex_lock(&gMxL251_mutex);
	rc = get_SSI_info(pCtrl->id, strength);
	mutex_unlock(&gMxL251_mutex);
	return rc;
}

static int AVL6762_Read_BER(struct dvb_frontend *fe, u32 *ber)
{
	*ber = 0;
	return 0;
}

static int AVL6762_Read_Snr(struct dvb_frontend *fe, u16 *snr)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	u32 snr_dbx100 = 0;
	int rc;

	*snr = 0;
	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg_dev("avl6762 uninit/suspend");
		return 0;
	}

	mutex_lock(&gMxL251_mutex);
	if (signalcheckTMO) {
		if (AVL_Demod_GetSNR(&snr_dbx100, pCtrl->id) == AVL_EC_OK) {
			*snr = (u16)snr_dbx100;
			pr_dbg_dev("snr_dbx100=%d", snr_dbx100);
		}
	}

	rc = get_SQI_info(pCtrl->id, snr);
	mutex_unlock(&gMxL251_mutex);
	return rc;
}

static int AVL6762_Set_param(struct dvb_frontend *fe)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;

	pCtrl->avl6762_param.freq = c->frequency / 1000;
	if (c->bandwidth_hz == 8000000)
		pCtrl->avl6762_param.bw = 8 * 1000;
	else if (c->bandwidth_hz == 7000000)
		pCtrl->avl6762_param.bw = 7 * 1000;
	else if (c->bandwidth_hz == 6000000)
		pCtrl->avl6762_param.bw = 6 * 1000;
	else
		pCtrl->avl6762_param.bw = 8 * 1000;

	pCtrl->avl6762_param.symbol_rate = c->symbol_rate;
	if (c->modulation <= 1)
		pCtrl->avl6762_param.modulation = 0;
	else
		pCtrl->avl6762_param.modulation = c->modulation;

	return 0;
}

static int AVL6762_set_property(struct dvb_frontend *fe,
				struct dtv_property *tvp)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	int fe_mode = SYS_UNDEFINED;
	int return_code = 0;

	if (pCtrl->bSuspend) {
		pr_dbg_dev("AVL6762 suspend");
		return 0;
	}
	if ((!pCtrl->initflag) && (tvp->cmd != DTV_DELIVERY_SYSTEM)) {
		pr_dbg_dev("AVL6762 uninit");
		return 0;
	}

	mutex_lock(&gMxL251_mutex);
	switch (tvp->cmd) {
	case DTV_DELIVERY_SYSTEM:
		fe_mode = tvp->u.data;
		return_code = AVL6762_fe_enter_mode(pCtrl, fe_mode);
		break;

	case DTV_STREAM_ID:
	case DTV_DVBT2_PLP_ID:
		pr_dbg_dev("[AVL6762_set_property]plp_id is %d,cmd is %d",
			   tvp->u.data, tvp->cmd);
		pCtrl->avl6762_param.plp_id =
			(tvp->u.data == NO_STREAM_ID_FILTER) ? 0xFFFF : tvp->u.data;
		break;

	default:
		break;
	}
	mutex_unlock(&gMxL251_mutex);

	return return_code;
}

static int AVL6762_get_property(struct dvb_frontend *fe,
				struct dtv_property *tvp)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	AVL_uchar aPLPIds[256];
	AVL_uchar num_plp = 0;

	pr_dbg_dev("[AVL6762_get_property]cmd %d", tvp->cmd);
	mutex_lock(&gMxL251_mutex);
	switch (tvp->cmd) {
	case DTV_TS_INPUT:
		tvp->u.data = pCtrl->ts;
		break;

	case DTV_DELIVERY_SYSTEM:
		tvp->u.data = pCtrl->avl6762_param.delivery_system;
		pr_dbg_dev("[AVL6762_get_property]DTV_DELIVERY_SYSTEM %d", tvp->u.data);
		break;

	case DTV_DVBT2_PLP_ID: {
		void __user *user_ptr;

#ifdef CONFIG_COMPAT
		if (in_compat_syscall())
			user_ptr = compat_ptr((compat_uptr_t)(uintptr_t)tvp->u.buffer.reserved2);
		else
#endif
			user_ptr = (void __user *)tvp->u.buffer.reserved2;

		tvp->u.buffer.len = 0;
		tvp->u.buffer.reserved1[0] = 0;
		if (pCtrl->initflag && !pCtrl->bSuspend &&
		    pCtrl->avl6762_param.delivery_system == SYS_DVBT2 &&
		    user_ptr != NULL) {
			pr_dbg_dev("avl6762_param freq:%d,bw:%d,plp_id:%d",
				   pCtrl->avl6762_param.freq,
				   pCtrl->avl6762_param.bw,
				   pCtrl->avl6762_param.plp_id);
			AVL6762_get_dataPLPs(pCtrl->id, pCtrl->avl6762_param.freq,
					     pCtrl->avl6762_param.bw, aPLPIds, &num_plp);
			pr_dbg_dev("num_plp is %d,cmd is %d", num_plp, tvp->cmd);
			tvp->u.buffer.reserved1[0] = num_plp;
			if (num_plp > 0 &&
			    copy_to_user(user_ptr, aPLPIds, num_plp * sizeof(u8)))
				tvp->u.buffer.reserved1[0] = 0;
		}
		break;
	}

	default:
		break;
	}
	mutex_unlock(&gMxL251_mutex);

	return 0;
}

static enum dvbfe_algo get_frontend_algo(struct dvb_frontend *fe)
{
	return DVBFE_ALGO_HW;
}

static int AVL6762_Set_Frontend(struct dvb_frontend *fe,
				bool re_tune,
				unsigned int mode_flags,
				unsigned int *delay,
				enum fe_status *status)
{
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)fe->demodulator_priv;
	AVL_uchar s = 0;
	int rc;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg_dev("AVL6762 uninit/suspend");
		return 0;
	}

	if (!re_tune) {
		*delay = HZ / 5;
		rc = AVL6762_Read_Status(fe, status);
		return rc;
	}

	pr_dbg_dev("AVL6762_Set_Frontend frequency=%d,symbol_rate=%d,bw=%d,modulation=%d,inversion=%d",
		   c->frequency, c->symbol_rate, c->bandwidth_hz,
		   c->modulation, c->inversion);

	mutex_lock(&gMxL251_mutex);
	if (pCtrl->avl6762_param.delivery_system == SYS_UNDEFINED &&
	    c->delivery_system != SYS_UNDEFINED)
		pCtrl->avl6762_param.delivery_system = c->delivery_system;

	pr_dbg("%s: delivery_system = %d.", __func__, pCtrl->avl6762_param.delivery_system);
	if (AVL6762_Set_param(fe)) {
		mutex_unlock(&gMxL251_mutex);
		return -EINVAL;
	}
	switch (pCtrl->avl6762_param.delivery_system) {
	case SYS_DVBC_ANNEX_A:
	case SYS_DVBC_ANNEX_B:
		AVL_LockChannel_DVBC(pCtrl->id, pCtrl->avl6762_param.freq,
				     pCtrl->avl6762_param.symbol_rate, 0,
				     pCtrl->avl6762_param.modulation);
		break;

	case SYS_DVBT:
		AVL_LockChannel_T(pCtrl->id, pCtrl->avl6762_param.freq,
				  pCtrl->avl6762_param.bw, 1);
		break;

	case SYS_DVBT2:
		AVL_LockChannel_T2(pCtrl->id, pCtrl->avl6762_param.freq,
				   pCtrl->avl6762_param.bw,
				   AVL_DVBT2_PROFILE_BASE,
				   pCtrl->avl6762_param.plp_id);
		break;

	default:
		break;
	}
	pr_dbg_dev("AVL6762_Set_Frontend wait");
	rc = AVL_Check_LockStatus(pCtrl->id, &s);
	switch (s) {
	case 1:
		*status = FE_HAS_LOCK | FE_HAS_SIGNAL | FE_HAS_CARRIER | FE_HAS_VITERBI | FE_HAS_SYNC;
		break;
	case 2:
		*status = FE_HAS_CARRIER;
		break;
	default:
		*status = FE_TIMEDOUT;
		break;
	}
	pr_dbg_dev("AVL6762_Set_Frontend status=%d", *status);

	mutex_unlock(&gMxL251_mutex);

	*delay = HZ / 5;

	return 0;
}

static int avl6762_fe_get_ops(struct dvb_frontend_ops *fe_ops, int mode)
{
	const char *fe_name = "AVL6762";

	strscpy(fe_ops->info.name, fe_name, sizeof(fe_ops->info.name));

#ifdef CONFIG_AMLOGIC_DVB_COMPAT
	if (mode == SYS_DVBT || mode == SYS_DVBT2)
		fe_ops->info.type = FE_OFDM;
	else
		fe_ops->info.type = FE_QAM;
#endif
	fe_ops->info.frequency_min_hz = 44000000;
	fe_ops->info.frequency_max_hz = 1002000000;
	fe_ops->info.frequency_stepsize_hz = 0;
	fe_ops->info.frequency_tolerance_hz = 0;
	fe_ops->info.caps =
		FE_CAN_QPSK | FE_CAN_QAM_16 |
		FE_CAN_QAM_64 | FE_CAN_QAM_128 | FE_CAN_QAM_256 |
		FE_CAN_TRANSMISSION_MODE_AUTO |
		FE_CAN_GUARD_INTERVAL_AUTO |
		FE_CAN_HIERARCHY_AUTO |
		FE_CAN_RECOVER | FE_CAN_INVERSION_AUTO;

	fe_ops->tune = AVL6762_Set_Frontend;
	fe_ops->get_frontend_algo = get_frontend_algo;
	fe_ops->read_status = AVL6762_Read_Status;
	fe_ops->read_signal_strength = AVL6762_Read_Signal_Strength;
	fe_ops->read_ber = AVL6762_Read_BER;
	fe_ops->read_snr = AVL6762_Read_Snr;
	fe_ops->set_voltage = AVL6762_Set_Voltage;
	fe_ops->set_property = AVL6762_set_property;
	fe_ops->get_property = AVL6762_get_property;

	fe_ops->delsys[0] = SYS_DVBT;
	fe_ops->delsys[1] = SYS_DVBT2;
	fe_ops->delsys[2] = SYS_DVBC_ANNEX_A;
	fe_ops->delsys[3] = SYS_DVBC_ANNEX_B;

	return 0;
}

static int AVL6762_fe_enter_mode(AVLFE_CTRL_T *pCtrl, int mode)
{
	AVL_DemodMode eStartupMode;

	pr_dbg_dev("==demod init AVL6762_fe_enter_mode %d", mode);

	if (mode == pCtrl->avl6762_param.delivery_system) {
		pr_dbg_dev("Already same mode");
		return 0;
	}
	if (mode == SYS_ANALOG)
		return 0;

	switch (mode) {
	case SYS_DVBT:
	case SYS_DVBT2:
		if (pCtrl->avl6762_param.delivery_system == SYS_UNDEFINED ||
		    pCtrl->avl6762_param.delivery_system == SYS_DVBT ||
		    pCtrl->avl6762_param.delivery_system == SYS_DVBT2) {
			pCtrl->avl6762_param.delivery_system = mode;
			return 0;
		}
		break;

	case SYS_DVBC_ANNEX_A:
	case SYS_DVBC_ANNEX_B:
		pCtrl->avl6762_param.bJ83B = mode;
		break;

	default:
		pr_dbg_dev("Unsupported delivery system");
		return -1;
	}

	memset(&pCtrl->avl6762_param, 0, sizeof(pCtrl->avl6762_param));
	pCtrl->avl6762_param.delivery_system = mode;
	pCtrl->avl6762_param.plp_id = 0xFFFF;

	AVL6762_Reset(pCtrl);

	switch (mode) {
	case SYS_DVBC_ANNEX_A:
	case SYS_DVBC_ANNEX_B:
		eStartupMode = AVL_DVBC;
		break;

	case SYS_DVBT:
	case SYS_DVBT2:
		eStartupMode = AVL_DVBTX;
		break;

	default:
		return -1;
	}

	if (AVL6762_Init(pCtrl, eStartupMode, pCtrl->id) == AVL_EC_OK) {
		pCtrl->initflag = 1;
		AVL6762_Set_Voltage(&pCtrl->fe, SEC_VOLTAGE_OFF);
	}
	return 0;
}

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
static void avl6762_early_suspend(struct early_suspend *handler)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)handler->param;

	pr_dbg_dev("avl6762_early_suspend");

#ifdef USE_EARLY_POWEROFF_FRONTEND
	mutex_lock(&gMxL251_mutex);
	if (pCtrl->initflag) {
		enum fe_sec_voltage voltage = pCtrl->cur_ant_voltage;

		AVL6762_SetTunerPowerMode(pCtrl->id, 2);
		AVL6762_Set_Voltage(&pCtrl->fe, SEC_VOLTAGE_OFF);
		pCtrl->cur_ant_voltage = voltage;

		if (gpio_is_valid(pCtrl->pinReset)) {
			gpio_direction_output(pCtrl->pinReset, pCtrl->vReset);
			gpio_direction_input(pCtrl->pinReset);
		}
	}

	pCtrl->bSuspend = 1;
	mutex_unlock(&gMxL251_mutex);
#endif
}

static void avl6762_early_resume(struct early_suspend *handler)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)handler->param;

	pr_dbg_dev("avl6762_early_resume");

#ifdef USE_EARLY_POWEROFF_FRONTEND
	mutex_lock(&gMxL251_mutex);
	if (pCtrl->initflag) {
		msleep(100);
		AVL6762_Reset(pCtrl);

		switch (pCtrl->avl6762_param.delivery_system) {
		case SYS_DVBC_ANNEX_A:
		case SYS_DVBC_ANNEX_B:
			AVL6762_Init(pCtrl, AVL_DVBC, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_DVBC(pCtrl->id, pCtrl->avl6762_param.freq,
						     pCtrl->avl6762_param.symbol_rate, 0,
						     pCtrl->avl6762_param.modulation);
			break;

		case SYS_DVBT:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_T(pCtrl->id, pCtrl->avl6762_param.freq,
						  pCtrl->avl6762_param.bw, 0);
			break;

		case SYS_DVBT2:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_T2(pCtrl->id, pCtrl->avl6762_param.freq,
						   pCtrl->avl6762_param.bw,
						   AVL_DVBT2_PROFILE_BASE,
						   pCtrl->avl6762_param.plp_id);
			break;

		default:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			break;
		}
	}

	pCtrl->bSuspend = 0;

	if (pCtrl->initflag)
		AVL6762_Set_Voltage(&pCtrl->fe, pCtrl->cur_ant_voltage);
	mutex_unlock(&gMxL251_mutex);
#endif
}
#endif

static int avl_fe_probe(struct platform_device *pdev)
{
	AVLFE_CTRL_T *pCtrl;
	struct aml_dvb *dvb = aml_get_dvb_device();
	struct platform_device *pDVBdev;
	struct device_node *node = NULL;
	u32 value;
	char buf[32];
	int ret;

	pr_dbg("=========================demod init");

	if (!dvb || !dvb->pdev || !dvb->dev || !dvb->pdev->dev.of_node) {
		pr_err("%s dvb device not ready\n", __func__);
		return -ENODEV;
	}
	pDVBdev = dvb->pdev;

	pCtrl = kzalloc(sizeof(AVLFE_CTRL_T), GFP_KERNEL);
	if (!pCtrl)
		return -ENOMEM;

	pCtrl->pdev = pdev;
	pCtrl->bSuspend = 0;
	pCtrl->fe.id = pCtrl->id = pdev->id;
	pCtrl->avl6762_param.plp_id = 0xFFFF;
	pCtrl->i2c_addr = AVL6762_DEFAULT_I2C_ADDR;
	pCtrl->tuner_type = AVL6762_DEFAULT_TUNER_TYPE;
	pCtrl->pinReset = -1;
	pCtrl->pinAntPower = -1;
	pCtrl->vReset = 0;
	pCtrl->vAntPowerOn = 0;
	pCtrl->ts = 0;

	snprintf(buf, sizeof(buf), "dtv_demod%d_i2c_adap", pdev->id);
	node = of_parse_phandle(pDVBdev->dev.of_node, buf, 0);
	if (node) {
		pCtrl->i2c_adap = of_find_i2c_adapter_by_node(node);
		of_node_put(node);
	}
	if (!pCtrl->i2c_adap) {
		pr_err("%s failed to get i2c adapter\n", __func__);
		ret = -ENODEV;
		goto err_free;
	}

	snprintf(buf, sizeof(buf), "dtv_demod%d_i2c_addr", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->i2c_addr = (unsigned char)value;

	snprintf(buf, sizeof(buf), "dtv_demod%d_reset_gpio", pdev->id);
	pCtrl->pinReset = of_get_named_gpio_flags(pDVBdev->dev.of_node, buf, 0, NULL);

	snprintf(buf, sizeof(buf), "dtv_demod%d_reset_value", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->vReset = value;

	snprintf(buf, sizeof(buf), "dtv_demod%d_ant_power_gpio", pdev->id);
	pCtrl->pinAntPower = of_get_named_gpio_flags(pDVBdev->dev.of_node, buf, 0, NULL);

	snprintf(buf, sizeof(buf), "dtv_demod%d_ant_poweron_value", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->vAntPowerOn = value;

	snprintf(buf, sizeof(buf), "fe%d_ts", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->ts = value;

	pCtrl->bSerialMode = (pCtrl->ts < TS_IN_COUNT &&
			      dvb->ts[pCtrl->ts].mode == AM_TS_SERIAL) ? 1 : 0;

	snprintf(buf, sizeof(buf), "dtv_demod%d_tuner_type", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->tuner_type = value;

	snprintf(buf, sizeof(buf), "dtv_demod%d_ts_drive", pdev->id);
	ret = of_property_read_u32(pDVBdev->dev.of_node, buf, &value);
	if (!ret)
		pCtrl->tsDriveMode = value;

	if (gpio_is_valid(pCtrl->pinReset)) {
		ret = gpio_request(pCtrl->pinReset, "avl6762_reset");
		if (ret) {
			pr_dbg("reset gpio %d unavailable (%d), skipping avl6762",
			       pCtrl->pinReset, ret);
			goto err_i2c;
		}
		pCtrl->reset_requested = true;
	}

	if (gpio_is_valid(pCtrl->pinAntPower)) {
		ret = gpio_request(pCtrl->pinAntPower, "avl6762_ant_pwr");
		if (ret) {
			pr_dbg("ant power gpio %d unavailable (%d), skipping avl6762",
			       pCtrl->pinAntPower, ret);
			goto err_reset_gpio;
		}
		pCtrl->ant_power_requested = true;
		gpio_direction_output(pCtrl->pinAntPower, !pCtrl->vAntPowerOn);
	}

	AVL6762_Reset(pCtrl);

	avl6762_fe_get_ops(&pCtrl->fe.ops, SYS_DVBT);
	pCtrl->fe.demodulator_priv = pCtrl;

	if (AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id) != AVL_EC_OK) {
		pr_dbg("avl6762 demod not detected at i2c addr 0x%02x", pCtrl->i2c_addr);
		gstChipInternalArray[pCtrl->id].pDev = NULL;
		ret = -ENODEV;
		goto err_ant_gpio;
	}
	pCtrl->initflag = 1;
	AVL6762_Set_Voltage(&pCtrl->fe, SEC_VOLTAGE_OFF);

	pCtrl->dvb_adapter = aml_dvb_get_adapter(dvb->dev);
	if (!pCtrl->dvb_adapter) {
		pr_error("failed to get dvb adapter\n");
		gstChipInternalArray[pCtrl->id].pDev = NULL;
		ret = -ENODEV;
		goto err_ant_gpio;
	}

	ret = dvb_register_frontend(pCtrl->dvb_adapter, &pCtrl->fe);
	if (ret) {
		pr_error("register fe%d failed (%d)\n", pCtrl->id, ret);
		gstChipInternalArray[pCtrl->id].pDev = NULL;
		goto err_adapter;
	}

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	pCtrl->stEarly.level = EARLY_SUSPEND_LEVEL_BLANK_SCREEN - 15;
	pCtrl->stEarly.suspend = avl6762_early_suspend;
	pCtrl->stEarly.resume = avl6762_early_resume;
	pCtrl->stEarly.param = pCtrl;
	register_early_suspend(&pCtrl->stEarly);
#endif

	platform_set_drvdata(pdev, pCtrl);

	pr_dbg("[avl_fe..] probe ok.");

	return 0;

err_adapter:
	aml_dvb_put_adapter(pCtrl->dvb_adapter);
err_ant_gpio:
	if (pCtrl->ant_power_requested)
		gpio_free(pCtrl->pinAntPower);
err_reset_gpio:
	if (pCtrl->reset_requested)
		gpio_free(pCtrl->pinReset);
err_i2c:
	i2c_put_adapter(pCtrl->i2c_adap);
err_free:
	kfree(pCtrl);
	return ret;
}

static int avl_fe_remove(struct platform_device *pdev)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)platform_get_drvdata(pdev);

	if (!pCtrl)
		return 0;

	pr_dbg_dev("=========================demod release");

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	unregister_early_suspend(&pCtrl->stEarly);
#endif

	dvb_unregister_frontend(&pCtrl->fe);
	if (pCtrl->dvb_adapter)
		aml_dvb_put_adapter(pCtrl->dvb_adapter);

	gstChipInternalArray[pCtrl->id].pDev = NULL;

	if (pCtrl->ant_power_requested)
		gpio_free(pCtrl->pinAntPower);
	if (pCtrl->reset_requested)
		gpio_free(pCtrl->pinReset);
	if (pCtrl->i2c_adap)
		i2c_put_adapter(pCtrl->i2c_adap);

	platform_set_drvdata(pdev, NULL);
	kfree(pCtrl);
	return 0;
}

static int avl_fe_suspend(struct platform_device *pdev, pm_message_t state)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)platform_get_drvdata(pdev);

	if (!pCtrl)
		return 0;

	pr_dbg_dev("AVL6762_fe_suspend %d", state.event);

#ifndef USE_EARLY_POWEROFF_FRONTEND
	mutex_lock(&gMxL251_mutex);
	if (pCtrl->initflag) {
		enum fe_sec_voltage voltage = pCtrl->cur_ant_voltage;

		AVL6762_SetTunerPowerMode(pCtrl->id, 2);
		AVL6762_Set_Voltage(&pCtrl->fe, SEC_VOLTAGE_OFF);
		pCtrl->cur_ant_voltage = voltage;

		if (gpio_is_valid(pCtrl->pinReset)) {
			gpio_direction_output(pCtrl->pinReset, pCtrl->vReset);
			gpio_direction_input(pCtrl->pinReset);
		}
	}

	pCtrl->bSuspend = 1;
	mutex_unlock(&gMxL251_mutex);
#endif

	return 0;
}

static int avl_fe_resume(struct platform_device *pdev)
{
	AVLFE_CTRL_T *pCtrl = (AVLFE_CTRL_T *)platform_get_drvdata(pdev);

	if (!pCtrl)
		return 0;

	pr_dbg_dev("AVL6762_fe_resume");

#ifndef USE_EARLY_POWEROFF_FRONTEND
	mutex_lock(&gMxL251_mutex);
	if (pCtrl->initflag) {
		msleep(100);
		AVL6762_Reset(pCtrl);

		switch (pCtrl->avl6762_param.delivery_system) {
		case SYS_DVBC_ANNEX_A:
		case SYS_DVBC_ANNEX_B:
			AVL6762_Init(pCtrl, AVL_DVBC, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_DVBC(pCtrl->id, pCtrl->avl6762_param.freq,
						     pCtrl->avl6762_param.symbol_rate, 0,
						     pCtrl->avl6762_param.modulation);
			break;

		case SYS_DVBT:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_T(pCtrl->id, pCtrl->avl6762_param.freq,
						  pCtrl->avl6762_param.bw, 0);
			break;

		case SYS_DVBT2:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			if (pCtrl->avl6762_param.freq)
				AVL_LockChannel_T2(pCtrl->id, pCtrl->avl6762_param.freq,
						   pCtrl->avl6762_param.bw,
						   AVL_DVBT2_PROFILE_BASE,
						   pCtrl->avl6762_param.plp_id);
			break;

		default:
			AVL6762_Init(pCtrl, AVL_DVBTX, pCtrl->id);
			break;
		}
	}

	pCtrl->bSuspend = 0;

	if (pCtrl->initflag)
		AVL6762_Set_Voltage(&pCtrl->fe, pCtrl->cur_ant_voltage);
	mutex_unlock(&gMxL251_mutex);
#endif

	return 0;
}

static struct platform_driver avl_fe_driver = {
	.probe   = avl_fe_probe,
	.remove  = avl_fe_remove,
	.suspend = avl_fe_suspend,
	.resume  = avl_fe_resume,
	.driver  = {
		.name = "avl-dvb-fe",
		.owner = THIS_MODULE,
	}
};

static void avl_dev_release(struct device *dev)
{
	pr_dbg("%s: enter", __func__);
}

static struct platform_device avl_fe_device[FE_DEV_COUNT] = {
	{
		.name = "avl-dvb-fe",
		.id   = -1,
		.dev  = {
			.release = avl_dev_release,
		},
	},
	{
		.name = "avl-dvb-fe",
		.id   = -1,
		.dev  = {
			.release = avl_dev_release,
		},
	}
};

static int __init avl_fe_init(void)
{
	struct aml_dvb *dvb = aml_get_dvb_device();
	int i, ret, bound = 0;

	pr_dbg("register AVL6762 demod driver");
	if (!dvb || !dvb->pdev || !dvb->pdev->dev.of_node) {
		pr_err("%s no dvb device.\n", __func__);
		return -ENODEV;
	}

	ret = platform_driver_register(&avl_fe_driver);
	if (ret)
		return ret;

	for (i = 0; i < FE_DEV_COUNT; i++) {
		char buf[32];
		const char *str = NULL;
		bool should_probe = false;

		snprintf(buf, sizeof(buf), "dtv_demod%d", i);
		ret = of_property_read_string(dvb->pdev->dev.of_node, buf, &str);
		if (!ret && str) {
			if (!strcmp(str, "Avl6762") || !strcmp(str, "auto"))
				should_probe = true;
		} else if (i == 0) {
			should_probe = true;
		}

		if (!should_probe)
			continue;

		avl_fe_device[i].id = i;
		ret = platform_device_register(&avl_fe_device[i]);
		if (ret) {
			avl_fe_device[i].id = -1;
			continue;
		}
		if (!platform_get_drvdata(&avl_fe_device[i])) {
			platform_device_unregister(&avl_fe_device[i]);
			avl_fe_device[i].id = -1;
		} else {
			bound++;
		}
	}

	if (!bound) {
		platform_driver_unregister(&avl_fe_driver);
		return -ENODEV;
	}

	return 0;
}

static void __exit avl_fe_exit(void)
{
	int i;

	pr_dbg("unregister AVL6762 demod driver");
	for (i = 0; i < FE_DEV_COUNT; i++) {
		if (avl_fe_device[i].id >= 0) {
			pr_dbg("unregister fe %d", avl_fe_device[i].id);
			platform_device_unregister(&avl_fe_device[i]);
			avl_fe_device[i].id = -1;
		}
	}
	platform_driver_unregister(&avl_fe_driver);
}

module_init(avl_fe_init);
module_exit(avl_fe_exit);

MODULE_DESCRIPTION("AVL6762 C/T/T2 Demodulator driver");
MODULE_AUTHOR("Kengwayd.Dong");
MODULE_LICENSE("GPL");
