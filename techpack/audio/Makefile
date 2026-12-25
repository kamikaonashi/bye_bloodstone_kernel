# SPDX-License-Identifier: GPL-2.0-only
# These names are local to the retained subtree. In particular SOUNDWIRE
# means the vendor SWR bus, not the incompatible upstream SoundWire bus.
audio-options := PINCTRL_LPI AUDIO_EXT_CLK SND_SOC_WCD9XXX_V2 SND_SOC_WCD_MBHC \
	WCD9XXX_CODEC_CORE_V2 MSM_CDC_PINCTRL MSM_QDSP6V2_CODECS \
	MSM_QDSP6_APRV2_RPMSG MSM_ADSP_LOADER REGMAP_SWR MSM_QDSP6_SSR \
	MSM_QDSP6_PDR MSM_QDSP6_NOTIFIER SND_SOC_MSM_QDSP6V2_INTF \
	SOUNDWIRE SOUNDWIRE_MSTR_CTRL SND_SOC_QDSP6V2 SND_SOC_WCD_MBHC_ADC \
	QTI_PP SND_HWDEP_ROUTING SND_SOC_MSM_STUB SND_SOC_BOLERO \
	VA_MACRO RX_MACRO TX_MACRO SND_SOC_WCD_IRQ SND_SOC_WCD938X \
	SND_SOC_WCD938X_SLAVE SND_SOC_WCD937X SND_SOC_WCD937X_SLAVE \
	SND_SOC_WSA881X_ANALOG WSA881X_TEMP_SENSOR_DISABLE SND_SOC_HOLI \
	SND_EVENT DIGITAL_CDC_RSC_MGR TDM_DISABLE AUXPCM_DISABLE \
	SND_SOC_SIA81XX SND_SOC_AW87XXX SND_SOC_FS1815
# y: built in; m: the vendor *_dlkm modules (as 6.1 / vendor GKI)
$(foreach option,$(audio-options),$(eval export CONFIG_$(option) := $(CONFIG_QTI_AUDIO_HOLI)))
subdir-ccflags-y += -I$(srctree)/techpack/audio/include
subdir-ccflags-y += -I$(srctree)/techpack/audio/include/uapi
subdir-ccflags-y += -I$(srctree)/techpack/audio/include/uapi/audio
subdir-ccflags-y += -I$(srctree)/techpack/audio/include/asoc
subdir-ccflags-y += -include $(srctree)/techpack/audio/config/holiautoconf.h
subdir-ccflags-y += -include $(srctree)/techpack/audio/include/audio-compat.h
subdir-ccflags-y += -DCONFIG_SND_SOC_FS1815=1 -DCONFIG_SND_SOC_SIA81XX=1
subdir-ccflags-y += -DCONFIG_QCOM_FSA4480_I2C=1
# The vendor cross-object entry points predate -Wmissing-prototypes.
subdir-ccflags-y += -Wno-missing-prototypes
obj-y += soc/ dsp/ ipc/ asoc/
