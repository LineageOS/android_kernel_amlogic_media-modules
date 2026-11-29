#define USE_EARLY_POWEROFF_FRONTEND

/*****************************************************************
**        Filename : cxd2856.c
**
**  comment:
**        Driver for cxd2856 demodulator
**  author :
**	    Kengwayd.Dong
**  version :
**	    v1.0	 2019.5.19
*****************************************************************/

/*
    Driver for cxd2856 demodulator
*/
#define pr_dbg(str, ...) pr_info("CXD2856: " str "\n", ## __VA_ARGS__)

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include <linux/gpio.h>
#include <linux/kthread.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/compat.h>
#include <linux/of.h>
#include <linux/of_gpio.h>

#include <linux/amlogic/aml_gpio_consumer.h>

#include "cxd2856.h"

#define CXD2856_DEFAULT_I2C_ADDR 0xD8

MODULE_PARM_DESC(Demo_type0, "Demo0 type");
static char *Demo_type0 = " ";
module_param(Demo_type0, charp, 0644);

MODULE_PARM_DESC(Tuner_type0, "Tuner0 Type");
static char *Tuner_type0 = " ";
module_param(Tuner_type0, charp, 0644);

static sony_dvbt2_tune_param_t dvbt2_tuneParam;
static sony_dvbt_tune_param_t dvbt_tuneParam;

static const char *Common_Result[13] = {
	"OK", "Argument Error", "I2C Error", "SW State Error",
	"HW State Error", "Timeout", "Unlock", "Out of Range",
	"No Support", "Cancelled", "Other Error", "Overflow", "OK - Confirm"
};

static int CXD2856_Reset(CXD2856_CTRL_T *pCtrl)
{
	if (!gpio_is_valid(pCtrl->pinReset))
		return 0;

	gpio_direction_output(pCtrl->pinReset, pCtrl->vReset);
	msleep(20);
	gpio_direction_output(pCtrl->pinReset, !pCtrl->vReset);
	msleep(200);

	return 0;
}

static int CXD2856_Set_TC_Voltage_Int(struct dvb_frontend *fe, enum fe_sec_voltage voltage)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg("CXD2856 uninit/suspend");
		return 0;
	}

	if (!gpio_is_valid(pCtrl->pinAntPower))
		return 0;

	if (voltage == SEC_VOLTAGE_OFF)
		gpio_direction_output(pCtrl->pinAntPower, !pCtrl->vAntPowerOn);
	else
		gpio_direction_output(pCtrl->pinAntPower, pCtrl->vAntPowerOn);

	return 0;
}

static int CXD2856_Set_Voltage(struct dvb_frontend *fe, enum fe_sec_voltage voltage)
{
	CXD2856_Set_TC_Voltage_Int(fe, voltage);
	return 0;
}

static int cxd2856_GetLockStatus(CXD2856_CTRL_T *pCtrl)
{
	uint8_t syncStat = 0, tsLocked = 0, unlockDet = 0;
	int s = 0;
	sony_result_t result = SONY_RESULT_OK;

	if (pCtrl->delivery_system == SYS_DVBT2)
		result = sony_demod_dvbt2_monitor_SyncStat(&pCtrl->demod, &syncStat, &tsLocked, &unlockDet);
	else
		result = sony_demod_dvbt_monitor_SyncStat(&pCtrl->demod, &syncStat, &tsLocked, &unlockDet);

	if (result == SONY_RESULT_OK && tsLocked)
		s = 1;

	return s;
}

static int cxd2856_read_status(struct dvb_frontend *fe, enum fe_status *status)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;
	int s;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg("cxd2856 uninit/suspend");
		return -ECANCELED;
	}

	s = cxd2856_GetLockStatus(pCtrl);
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
	return 0;
}

static int cxd2856_read_ber(struct dvb_frontend *fe, u32 *ber)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg("cxd2856 uninit/suspend");
		return -ECANCELED;
	}

	*ber = 0;

	return 0;
}

static int cxd2856_read_signal_strength(struct dvb_frontend *fe, u16 *psStrength)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;
	int32_t level = 0, iStrength;
	sony_result_t result = SONY_RESULT_OK;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg("cxd2856 uninit/suspend");
		return -ECANCELED;
	}

	result = sony_integ_dvbt_t2_monitor_RFLevel(&pCtrl->integ, &level);
	if (result != SONY_RESULT_OK) {
		pr_dbg("cxd2856_read_signal_strength error:%d", result);
		return -EIO;
	}

	if (level > -1000)
		iStrength = 100;
	else if (level > -36000)
		iStrength = 90 + (level + 36000) / 3600;
	else if (level > -50000)
		iStrength = 60 + (level + 50000) * 3 / 1400;
	else if (level > -92000)
		iStrength = (level + 92000) * 6 / 4200;
	else
		iStrength = 0;

	*psStrength = iStrength;

	return 0;
}

static int cxd2856_read_snr(struct dvb_frontend *fe, u16 *snr)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;
	int32_t quality = 0;
	sony_result_t result = SONY_RESULT_OK;

	if (!pCtrl->initflag || pCtrl->bSuspend) {
		pr_dbg("cxd2856 uninit/suspend");
		return -ECANCELED;
	}

	*snr = 0;
	if (pCtrl->delivery_system == SYS_DVBT2)
		result = sony_demod_dvbt2_monitor_SNR(&pCtrl->demod, &quality);
	else
		result = sony_demod_dvbt_monitor_SNR(&pCtrl->demod, &quality);

	if (result != SONY_RESULT_OK)
		return 0;

	if (quality > 30000)
		*snr = 100;
	else if (quality < 13800)
		*snr = 5;
	else
		*snr = (quality - 13800) * 100 / (30000 - 13800);

	return 0;
}

static enum dvbfe_algo get_frontend_algo(struct dvb_frontend *fe)
{
	return DVBFE_ALGO_HW;
}

static sony_dtv_bandwidth_t get_bw(uint32_t bwHz, sony_dtv_bandwidth_t def)
{
	switch (bwHz) {
	case 1700 * 1000:
		return SONY_DTV_BW_1_7_MHZ;
	case 5000 * 1000:
		return SONY_DTV_BW_5_MHZ;
	case 6000 * 1000:
		return SONY_DTV_BW_6_MHZ;
	case 7000 * 1000:
		return SONY_DTV_BW_7_MHZ;
	case 8000 * 1000:
		return SONY_DTV_BW_8_MHZ;
	default:
		return def;
	}
}

static int cxd2856_set_frontend(struct dvb_frontend *fe,
				bool re_tune,
				unsigned int mode_flags,
				unsigned int *delay,
				enum fe_status *status)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	sony_result_t result = SONY_RESULT_OK;
	int rc;

	if (!pCtrl->initflag || pCtrl->bSuspend)
		return 0;

	if (!re_tune) {
		*delay = HZ / 5;
		rc = cxd2856_read_status(fe, status);
		return rc;
	}

	if (c->delivery_system != SYS_UNDEFINED)
		pCtrl->delivery_system = c->delivery_system;

	pr_dbg("cxd2856_set_frontend delivery_system=%d frequency=%d,symbol_rate=%d,bw=%d,modulation=%d,inversion=%d",
	       c->delivery_system, c->frequency, c->symbol_rate,
	       c->bandwidth_hz, c->modulation, c->inversion);

	if (pCtrl->delivery_system == SYS_DVBT2) {
		dvbt2_tuneParam.centerFreqKHz = c->frequency / 1000;
		dvbt2_tuneParam.bandwidth = get_bw(c->bandwidth_hz, SONY_DTV_BW_8_MHZ);
		dvbt2_tuneParam.profile = SONY_DVBT2_PROFILE_BASE;
		dvbt2_tuneParam.tuneInfo = SONY_DEMOD_DVBT2_TUNE_INFO_OK;
		result = sony_integ_dvbt2_Tune(&pCtrl->integ, &dvbt2_tuneParam);
		if (result == SONY_RESULT_OK_CONFIRM) {
			pr_info("CXD2856: sony_integ_dvbt2_Tune result = SONY_RESULT_OK_CONFIRM\n");
			result = SONY_RESULT_OK;
		}
	} else {
		dvbt_tuneParam.centerFreqKHz = c->frequency / 1000;
		dvbt_tuneParam.bandwidth = get_bw(c->bandwidth_hz, SONY_DTV_BW_8_MHZ);
		dvbt_tuneParam.profile = SONY_DVBT_PROFILE_HP;
		result = sony_integ_dvbt_Tune(&pCtrl->integ, &dvbt_tuneParam);
	}

	pr_dbg("cxd2856 result=%d", result);

	if (result == SONY_RESULT_OK)
		*status = FE_HAS_LOCK | FE_HAS_SIGNAL | FE_HAS_CARRIER | FE_HAS_VITERBI | FE_HAS_SYNC;
	else
		*status = FE_TIMEDOUT;

	*delay = HZ / 5;

	return 0;
}

static int CXD2856_Init(CXD2856_CTRL_T *pCtrl)
{
	sony_result_t result = SONY_RESULT_OK;
	sony_demod_create_param_t createParam;
	sony_tuner_terr_cable_t *pTunerTerrCable = NULL;
	sony_demod_iffreq_config_t iffreqConfig;

	memset(&createParam, 0, sizeof(createParam));
	createParam.xtalFreq = SONY_DEMOD_XTAL_24000KHz; /* 24MHz Xtal */
	createParam.i2cAddressSLVT = pCtrl->i2c_addr;
	createParam.tunerI2cConfig = SONY_DEMOD_TUNER_I2C_CONFIG_REPEATER; /* I2C repeater is used */

	result = drvi2c_aml_CreateI2c(&pCtrl->i2c, pCtrl->i2c_adap);
	if (result != SONY_RESULT_OK) {
		pr_dbg("drvi2c_aml_CreateI2c failed. (%s)", Common_Result[result]);
		return result;
	}

	result = sony_tuner_r836_Create(&pCtrl->tunerTerrCable, 0x34, &pCtrl->i2c, 0, 0, &pCtrl->r836);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_tuner_r836_Create failed. (%s)", Common_Result[result]);
		return result;
	}
	pTunerTerrCable = &pCtrl->tunerTerrCable;

	/* Construct sony_integ_t and sony_demod_t instances */
	result = sony_integ_Create(&pCtrl->integ, &pCtrl->demod, &createParam, &pCtrl->i2c, pTunerTerrCable);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_integ_Create failed. (%s)", Common_Result[result]);
		return result;
	}

	result = sony_integ_Initialize(&pCtrl->integ);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_integ_Initialize failed. (%s)", Common_Result[result]);
		return result;
	}

	memset(&iffreqConfig, 0, sizeof(iffreqConfig));
	iffreqConfig.configDVBT_6 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	iffreqConfig.configDVBT_7 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	iffreqConfig.configDVBT_8 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	iffreqConfig.configDVBT2_6 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	iffreqConfig.configDVBT2_7 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	iffreqConfig.configDVBT2_8 = SONY_DEMOD_IFFREQ_CONFIG_R836_5M;
	result = sony_demod_SetIFFreqConfig(&pCtrl->demod, &iffreqConfig);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_demod_SetIFFreqConfig failed. (%s)", Common_Result[result]);
		return result;
	}

	result = sony_demod_SetConfig(&pCtrl->demod, SONY_DEMOD_CONFIG_PARALLEL_SEL, 0);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_demod_SetConfig (SONY_DEMOD_CONFIG_PARALLEL_SEL) failed. (%s)", Common_Result[result]);
		return result;
	}

	result = sony_demod_SetConfig(&pCtrl->demod, SONY_DEMOD_CONFIG_SER_DATA_ON_MSB, 0);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_demod_SetConfig (SONY_DEMOD_CONFIG_SER_DATA_ON_MSB) failed. (%s)", Common_Result[result]);
		return result;
	}

	result = sony_demod_SetConfig(&pCtrl->demod, SONY_DEMOD_CONFIG_IFAGCNEG, 0);
	if (result != SONY_RESULT_OK) {
		pr_dbg("sony_demod_SetConfig (SONY_DEMOD_CONFIG_IFAGCNEG) failed. (%s)", Common_Result[result]);
		return result;
	}

	return result;
}

static int cxd2856_fe_enter_mode(CXD2856_CTRL_T *pCtrl, int mode)
{
	if (mode == pCtrl->delivery_system) {
		pr_dbg("Already same mode");
		return 0;
	}

	if (!pCtrl->initflag) {
		if (CXD2856_Init(pCtrl) != SONY_RESULT_OK)
			return -EIO;
		pCtrl->initflag = 1;
	}

	pCtrl->delivery_system = mode;

	return 0;
}

static int CXD2856_set_property(struct dvb_frontend *fe,
				struct dtv_property *tvp)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;
	int return_code = 0;

	if (pCtrl->bSuspend) {
		pr_dbg("CXD2856 suspend");
		return 0;
	}
	if ((!pCtrl->initflag) && (tvp->cmd != DTV_DELIVERY_SYSTEM)) {
		pr_dbg("CXD2856 uninit");
		return 0;
	}

	switch (tvp->cmd) {
	case DTV_DELIVERY_SYSTEM:
		return_code = cxd2856_fe_enter_mode(pCtrl, tvp->u.data);
		break;

	case DTV_STREAM_ID:
	case DTV_DVBT2_PLP_ID:
		pr_dbg("[CXD2856_set_property]plp_id is %d,cmd is %d", tvp->u.data, tvp->cmd);
		dvbt2_tuneParam.dataPlpId =
			(tvp->u.data == NO_STREAM_ID_FILTER) ? 0 : (uint8_t)tvp->u.data;
		break;

	default:
		break;
	}

	return return_code;
}

static int CXD2856_get_property(struct dvb_frontend *fe,
				struct dtv_property *tvp)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)fe->demodulator_priv;

	switch (tvp->cmd) {
	case DTV_TS_INPUT:
		tvp->u.data = pCtrl->ts;
		break;

	case DTV_DELIVERY_SYSTEM:
		tvp->u.data = pCtrl->delivery_system;
		break;

	case DTV_DVBT2_PLP_ID: {
		uint8_t numPLPs = 0;
		uint8_t plpIds[255];
		uint8_t mixed = 0;
		void __user *user_ptr;
		sony_result_t result;

#ifdef CONFIG_COMPAT
		if (in_compat_syscall())
			user_ptr = compat_ptr((compat_uptr_t)(uintptr_t)tvp->u.buffer.reserved2);
		else
#endif
			user_ptr = (void __user *)tvp->u.buffer.reserved2;

		if (pCtrl->initflag && !pCtrl->bSuspend &&
		    pCtrl->delivery_system == SYS_DVBT2 && user_ptr) {
			result = sony_integ_dvbt2_Scan_PrepareDataPLPLoop(&pCtrl->integ, plpIds, &numPLPs, &mixed);
			pr_dbg("get num_plp is %d (res=%d)", numPLPs, result);
			if (result == SONY_RESULT_OK) {
				tvp->u.buffer.reserved1[0] = numPLPs;
				if (numPLPs > 0 &&
				    copy_to_user(user_ptr, plpIds, numPLPs * sizeof(u8)))
					tvp->u.buffer.reserved1[0] = 0;
			} else {
				tvp->u.buffer.reserved1[0] = 0;
			}
		}
		break;
	}

	default:
		break;
	}
	return 0;
}

static int cxd2856_fe_get_ops(struct dvb_frontend_ops *fe_ops, int mode)
{
	const char *fe_name = "CXD2856";

	strscpy(fe_ops->info.name, fe_name, sizeof(fe_ops->info.name));
	if (mode != SYS_DVBT)
		return -EINVAL;

#ifdef CONFIG_AMLOGIC_DVB_COMPAT
	fe_ops->info.type = FE_OFDM;
#endif
	fe_ops->info.frequency_min_hz = 44000000;
	fe_ops->info.frequency_max_hz = 885000000;
	fe_ops->info.caps =
		FE_CAN_FEC_1_2 | FE_CAN_FEC_2_3 | FE_CAN_FEC_3_4 |
		FE_CAN_FEC_5_6 | FE_CAN_FEC_7_8 | FE_CAN_FEC_AUTO |
		FE_CAN_QPSK | FE_CAN_QAM_16 |
		FE_CAN_QAM_64 | FE_CAN_QAM_AUTO |
		FE_CAN_TRANSMISSION_MODE_AUTO |
		FE_CAN_GUARD_INTERVAL_AUTO |
		FE_CAN_HIERARCHY_AUTO |
		FE_CAN_RECOVER |
		FE_CAN_MUTE_TS;

	fe_ops->set_property = CXD2856_set_property;
	fe_ops->get_property = CXD2856_get_property;
	fe_ops->tune = cxd2856_set_frontend;
	fe_ops->get_frontend_algo = get_frontend_algo;
	fe_ops->read_status = cxd2856_read_status;
	fe_ops->read_ber = cxd2856_read_ber;
	fe_ops->read_signal_strength = cxd2856_read_signal_strength;
	fe_ops->read_snr = cxd2856_read_snr;
	fe_ops->set_voltage = CXD2856_Set_Voltage;

	fe_ops->delsys[0] = SYS_DVBT;
	fe_ops->delsys[1] = SYS_DVBT2;

	return 0;
}

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
static void cxd2856_early_suspend(struct early_suspend *handler)
{
#ifdef USE_EARLY_POWEROFF_FRONTEND
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)handler->param;
#endif

	pr_dbg("cxd2856_early_suspend");

#ifdef USE_EARLY_POWEROFF_FRONTEND
	pCtrl->bSuspend = 1;
#endif
}

static void cxd2856_early_resume(struct early_suspend *handler)
{
#ifdef USE_EARLY_POWEROFF_FRONTEND
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)handler->param;
#endif
	pr_dbg("cxd2856_early_resume");

#ifdef USE_EARLY_POWEROFF_FRONTEND
	CXD2856_Reset(pCtrl);
	if (pCtrl->initflag)
		CXD2856_Init(pCtrl);
	pCtrl->bSuspend = 0;
#endif
}
#endif

static int cxd2856_fe_probe(struct platform_device *pdev)
{
	CXD2856_CTRL_T *pCtrl;
	struct aml_dvb *dvb = aml_get_dvb_device();
	struct platform_device *pDVBdev;
	struct device_node *node;
	const char *str = NULL;
	u32 value;
	int ret;

	pr_dbg("=========================demod init");

	if (!dvb || !dvb->pdev || !dvb->dev || !dvb->pdev->dev.of_node) {
		pr_err("CXD2856: dvb device not ready\n");
		return -ENODEV;
	}
	pDVBdev = dvb->pdev;

	ret = of_property_read_string(pDVBdev->dev.of_node, "dtv_demod0", &str);
	if (!ret && str && strcmp(str, "cxd2856") != 0 && strcmp(str, "auto") != 0) {
		pr_dbg("dtv_demod0 is %s, skipping cxd2856", str);
		return -ENODEV;
	}

	pCtrl = kzalloc(sizeof(CXD2856_CTRL_T), GFP_KERNEL);
	if (!pCtrl)
		return -ENOMEM;

	pCtrl->pdev = pdev;
	pCtrl->bSuspend = 0;
	pCtrl->pinReset = -1;
	pCtrl->pinAntPower = -1;
	pCtrl->vReset = 0;
	pCtrl->vAntPowerOn = 0;
	pCtrl->i2c_addr = CXD2856_DEFAULT_I2C_ADDR;
	pCtrl->ts = 0;

	node = of_parse_phandle(pDVBdev->dev.of_node, "dtv_demod0_i2c_adap", 0);
	if (node) {
		pCtrl->i2c_adap = of_find_i2c_adapter_by_node(node);
		of_node_put(node);
	}
	if (!pCtrl->i2c_adap) {
		pr_err("CXD2856: failed to get i2c adapter\n");
		ret = -ENODEV;
		goto err_free;
	}

	ret = of_property_read_u32(pDVBdev->dev.of_node, "dtv_demod0_i2c_addr", &value);
	if (!ret)
		pCtrl->i2c_addr = (unsigned char)value;

	pCtrl->pinReset = of_get_named_gpio_flags(pDVBdev->dev.of_node,
						  "dtv_demod0_reset_gpio", 0, NULL);
	ret = of_property_read_u32(pDVBdev->dev.of_node, "dtv_demod0_reset_value", &value);
	if (!ret)
		pCtrl->vReset = value;

	pCtrl->pinAntPower = of_get_named_gpio_flags(pDVBdev->dev.of_node,
						     "dtv_demod0_ant_power_gpio", 0, NULL);
	ret = of_property_read_u32(pDVBdev->dev.of_node, "dtv_demod0_ant_poweron_value", &value);
	if (!ret)
		pCtrl->vAntPowerOn = value;

	ret = of_property_read_u32(pDVBdev->dev.of_node, "fe0_ts", &value);
	if (!ret)
		pCtrl->ts = value;

	if (gpio_is_valid(pCtrl->pinReset)) {
		ret = gpio_request(pCtrl->pinReset, "cxd2856_reset");
		if (ret) {
			pr_dbg("reset gpio %d unavailable (%d), skipping cxd2856",
			       pCtrl->pinReset, ret);
			goto err_i2c;
		}
		pCtrl->reset_requested = true;
	}

	if (gpio_is_valid(pCtrl->pinAntPower)) {
		ret = gpio_request(pCtrl->pinAntPower, "cxd2856_ant_pwr");
		if (ret) {
			pr_dbg("ant power gpio %d unavailable (%d), skipping cxd2856",
			       pCtrl->pinAntPower, ret);
			goto err_reset_gpio;
		}
		pCtrl->ant_power_requested = true;
		gpio_direction_output(pCtrl->pinAntPower, !pCtrl->vAntPowerOn);
	}

	CXD2856_Reset(pCtrl);
	if (CXD2856_Init(pCtrl) != SONY_RESULT_OK) {
		pr_dbg("cxd2856 demod not detected at i2c addr 0x%02x", pCtrl->i2c_addr);
		ret = -ENODEV;
		goto err_ant_gpio;
	}
	pCtrl->initflag = 1;
	pCtrl->delivery_system = SYS_DVBT;

	cxd2856_fe_get_ops(&pCtrl->fe.ops, SYS_DVBT);
	pCtrl->fe.demodulator_priv = pCtrl;

	pCtrl->dvb_adapter = aml_dvb_get_adapter(dvb->dev);
	if (!pCtrl->dvb_adapter) {
		pr_err("CXD2856: failed to get dvb adapter\n");
		ret = -ENODEV;
		goto err_ant_gpio;
	}

	ret = dvb_register_frontend(pCtrl->dvb_adapter, &pCtrl->fe);
	if (ret) {
		pr_err("CXD2856: register fe failed (%d)\n", ret);
		goto err_adapter;
	}

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	pCtrl->stEarly.level = EARLY_SUSPEND_LEVEL_BLANK_SCREEN - 15;
	pCtrl->stEarly.suspend = cxd2856_early_suspend;
	pCtrl->stEarly.resume = cxd2856_early_resume;
	pCtrl->stEarly.param = pCtrl;
	register_early_suspend(&pCtrl->stEarly);
#endif

	platform_set_drvdata(pdev, pCtrl);

	Demo_type0 = "cxd2856";
	pr_dbg("=========================Demo_type0====%s", Demo_type0);
	Tuner_type0 = "R836";
	pr_dbg("=========================Tuner_type0====%s", Tuner_type0);
	pr_dbg("[cxd2856_fe..] probe ok.");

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

static int cxd2856_fe_resume(struct platform_device *pdev)
{
#ifndef USE_EARLY_POWEROFF_FRONTEND
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)platform_get_drvdata(pdev);
#endif

	pr_dbg("cxd2856_fe_resume");

#ifndef USE_EARLY_POWEROFF_FRONTEND
	if (pCtrl) {
		CXD2856_Reset(pCtrl);
		if (pCtrl->initflag)
			CXD2856_Init(pCtrl);
		pCtrl->bSuspend = 0;
	}
#endif
	return 0;
}

static int cxd2856_fe_suspend(struct platform_device *pdev, pm_message_t state)
{
#ifndef USE_EARLY_POWEROFF_FRONTEND
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)platform_get_drvdata(pdev);
#endif

	pr_dbg("CXD2856_fe_suspend");

#ifndef USE_EARLY_POWEROFF_FRONTEND
	if (pCtrl)
		pCtrl->bSuspend = 1;
#endif
	return 0;
}

static int cxd2856_fe_remove(struct platform_device *pdev)
{
	CXD2856_CTRL_T *pCtrl = (CXD2856_CTRL_T *)platform_get_drvdata(pdev);

	if (!pCtrl)
		return 0;

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	unregister_early_suspend(&pCtrl->stEarly);
#endif

	dvb_unregister_frontend(&pCtrl->fe);
	if (pCtrl->dvb_adapter)
		aml_dvb_put_adapter(pCtrl->dvb_adapter);

	if (pCtrl->ant_power_requested)
		gpio_free(pCtrl->pinAntPower);
	if (pCtrl->reset_requested)
		gpio_free(pCtrl->pinReset);
	if (pCtrl->i2c_adap)
		i2c_put_adapter(pCtrl->i2c_adap);

	platform_set_drvdata(pdev, NULL);
	kfree(pCtrl);

	pr_info("%s: ok.\n", __func__);

	return 0;
}

static void cxd_dev_release(struct device *dev)
{
	pr_dbg("%s: enter", __func__);
}

static struct platform_driver cxd2856_fe_driver = {
	.probe   = cxd2856_fe_probe,
	.remove  = cxd2856_fe_remove,
	.suspend = cxd2856_fe_suspend,
	.resume  = cxd2856_fe_resume,
	.driver  = {
		.name = "cxd-dvb-fe",
		.owner = THIS_MODULE,
	}
};

static struct platform_device cxd_fe_device = {
	.name = "cxd-dvb-fe",
	.id   = 0,
	.dev  = {
		.release = cxd_dev_release,
	},
};

static int __init cxd2856_init(void)
{
	int ret;

	pr_dbg("register cxd2856 demod driver");
	ret = platform_driver_register(&cxd2856_fe_driver);
	if (ret)
		return ret;

	ret = platform_device_register(&cxd_fe_device);
	if (ret) {
		platform_driver_unregister(&cxd2856_fe_driver);
		return ret;
	}

	if (!platform_get_drvdata(&cxd_fe_device)) {
		platform_device_unregister(&cxd_fe_device);
		platform_driver_unregister(&cxd2856_fe_driver);
		return -ENODEV;
	}

	return 0;
}

static void __exit cxd2856_exit(void)
{
	pr_dbg("unregister cxd2856 demod driver");
	platform_device_unregister(&cxd_fe_device);
	platform_driver_unregister(&cxd2856_fe_driver);
}

module_init(cxd2856_init);
module_exit(cxd2856_exit);

MODULE_DESCRIPTION("cxd2856 DVB-T/T2 Demodulator driver");
MODULE_AUTHOR("Kengwayd.Dong");
MODULE_LICENSE("GPL");
