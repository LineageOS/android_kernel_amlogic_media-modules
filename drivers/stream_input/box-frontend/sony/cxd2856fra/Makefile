CXD_SRC := $(if $(filter /%,$(src)),$(src),$(srctree)/$(src))

ccflags-y += -I$(srctree)/include/media
ccflags-y += -I$(srctree)/../common_drivers/include
ccflags-y += -I$(CXD_SRC)/../../../parser/hw_demux

ccflags-y += -I$(CXD_SRC)
ccflags-y += -I$(CXD_SRC)/i2c
ccflags-y += -I$(CXD_SRC)/i2c/i2c_aml
ccflags-y += -I$(CXD_SRC)/lib
ccflags-y += -I$(CXD_SRC)/tuner
ccflags-y += -I$(CXD_SRC)/tuner/R836
ccflags-y += -I$(CXD_SRC)/dvb_terr

ccflags-y += -Wno-unused-variable -Wno-unused-function -Wno-missing-prototypes \
	-Wno-enum-conversion -Wno-self-assign

ccflags-y += -DSONY_DRIVER_BUILD_OPTION_CXD2856
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_J83B
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_DVBS_S2
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_DVBC
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_DVBC2
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_ISDBT
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_ISDBC
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_ISDBS
ccflags-y += -DSONY_DEMOD_SUPPORT_REMOVE_ISDBS3

MODULE_NAME = aml_fe_cxd2856
obj-$(CONFIG_AMLOGIC_FE_CXD2856) += $(MODULE_NAME).o

$(MODULE_NAME)-objs += cxd2856.o
$(MODULE_NAME)-objs += sony_common.o sony_demod.o sony_integ.o sony_stopwatch_port.o

$(MODULE_NAME)-objs += lib/sony_math.o

$(MODULE_NAME)-objs += i2c/sony_i2c.o
$(MODULE_NAME)-objs += i2c/i2c_aml/drvi2c_aml.o

$(MODULE_NAME)-objs += dvb_terr/sony_demod_dvbt.o dvb_terr/sony_integ_dvbt.o dvb_terr/sony_demod_dvbt_monitor.o
$(MODULE_NAME)-objs += dvb_terr/sony_demod_dvbt2.o dvb_terr/sony_integ_dvbt2.o dvb_terr/sony_demod_dvbt2_monitor.o
$(MODULE_NAME)-objs += dvb_terr/sony_integ_dvbt_t2.o

$(MODULE_NAME)-objs += tuner/R836/R836.o tuner/R836/sony_tuner_r836.o tuner/R836/R836_I2C.o
