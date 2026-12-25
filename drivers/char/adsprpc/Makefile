# SPDX-License-Identifier: GPL-2.0-only
# Vendor code (warnings not fatal)
ccflags-y += -Wno-error -Wno-format -Wno-missing-prototypes
ccflags-y += -I$(src) -DDSP_TRACE_INCLUDE_PATH=.

frpc-adsprpc-y := adsprpc.o adsprpc_rpmsg.o rproc_qcom_trace.o
frpc-adsprpc-$(CONFIG_COMPAT) += adsprpc_compat.o

obj-$(CONFIG_MSM_ADSPRPC) += frpc-adsprpc.o
