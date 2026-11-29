MODULE_NAME = aml_fe_avl6762
obj-$(CONFIG_AMLOGIC_FE_AVL6762) += $(MODULE_NAME).o

$(MODULE_NAME)-objs += avl6762.o AVL68XX_PortingExample.o
$(MODULE_NAME)-objs += src/AVL_Demod_CommonAPI.o \
		src/AVL_Demod_CommonInternal.o \
		src/AVL_Demod_Config.o \
		src/AVL_Demod_DVBTx.o \
		src/AVL_Demod_DVBC.o \
		src/AVL_Demod_ISDBT.o \
		src/user_defined_function.o

$(MODULE_NAME)-objs += R836/R836.o R836/R836_API.o R836/R836_I2C.o

AVL_SRC := $(if $(filter /%,$(src)),$(src),$(srctree)/$(src))

ccflags-y += -I$(AVL_SRC)
ccflags-y += -I$(AVL_SRC)/src
ccflags-y += -I$(AVL_SRC)/R836
ccflags-y += -I$(srctree)/include/media
ccflags-y += -I$(srctree)/../common_drivers/include
ccflags-y += -I$(AVL_SRC)/../../../parser/hw_demux

ccflags-y += -Wno-unused-variable -Wno-unused-function -Wno-missing-prototypes \
	-Wno-enum-conversion -Wno-self-assign
