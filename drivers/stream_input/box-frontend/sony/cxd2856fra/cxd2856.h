#ifndef _CXD2856_H_
#define _CXD2856_H_

#include <linux/version.h>
#include <linux/platform_device.h>
#include <linux/amlogic/pm.h>
#include <linux/i2c.h>
#include <linux/dvb/frontend.h>
#include <linux/dvb/aml_fe_ext.h>
#include <media/dvb_frontend.h>
#include "aml_dvb.h"

#include "sony_integ.h"
#include "sony_i2c.h"
#include "drvi2c_aml.h"
#include "sony_tuner_r836.h"

#include "sony_integ_dvbt.h"
#include "sony_demod_dvbt.h"
#include "sony_demod_dvbt_monitor.h"
#include "sony_integ_dvbt_t2.h"

#include "sony_integ_dvbt2.h"
#include "sony_demod_dvbt2.h"
#include "sony_demod_dvbt2_monitor.h"

typedef enum {
	ANT_STATUS_OFF,
	ANT_STATUS_ON,
	ANT_STATUS_FLOAT,
	ANT_STATUS_OVERLOAD,
} ANT_STATUS_T;

typedef struct {
	int initflag;
	int bSuspend;

	int bSerialTS;

	sony_demod_t             demod;          /**< Demod IC driver struct instance */
	sony_integ_t             integ;          /**< Integ struct instance */

	sony_i2c_t               i2c;            /**< I2C struct instance */

	sony_tuner_terr_cable_t  tunerTerrCable; /**< Terrestrial/Cable tuner driver instance */
	sony_r836_t              r836;

	enum fe_delivery_system  delivery_system;

	struct platform_device *pdev;
	struct dvb_adapter *dvb_adapter;
	struct dvb_frontend fe;
	struct i2c_adapter *i2c_adap;
	unsigned char i2c_addr;

	int pinReset;
	int vReset;
	bool reset_requested;

	int pinAntPower;
	int vAntPowerOn;
	bool ant_power_requested;

	int ts;

#if IS_ENABLED(CONFIG_AMLOGIC_LEGACY_EARLY_SUSPEND)
	struct early_suspend stEarly;
#endif
} CXD2856_CTRL_T;

#endif
