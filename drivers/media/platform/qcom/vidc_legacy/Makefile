# SPDX-License-Identifier: GPL-2.0-only
ccflags-y += -I$(src)/include -I$(src)/include/uapi -I$(src)/msm/vidc
ccflags-y += -I$(src)/compat -I$(srctree)/drivers/devfreq
ccflags-y += -include $(src)/compat/legacy_compat.h
ccflags-y += -DCONFIG_MSM_VIDC_V4L2=1
obj-$(CONFIG_MSM_VIDC_LEGACY) += msm_vidc_legacy.o
msm_vidc_legacy-y := $(addprefix msm/vidc/,msm_v4l2_vidc.o msm_vidc_platform.o \
 msm_vidc_common.o msm_vidc.o msm_vdec.o msm_venc.o msm_smem.o msm_vidc_debug.o \
 msm_vidc_res_parse.o hfi_common.o hfi_ar50_lt.o hfi_iris2.o \
 hfi_response_handler.o hfi_packetization.o vidc_hfi.o msm_vidc_clocks.o \
 msm_vidc_bus_ar50lite.o msm_vidc_bus_iris2.o msm_vidc_buffer_calculations.o legacy_fw.o)
ccflags-y += -Wno-error

# Vendor one-element arrays (HFI packets); the GKI UBSAN
# bounds trap panicked in venus_hfi_core_work_handler.
UBSAN_SANITIZE := n
