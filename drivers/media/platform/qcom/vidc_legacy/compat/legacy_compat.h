/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef LEGACY_VIDEO_COMPAT_H
#define LEGACY_VIDEO_COMPAT_H
#include <linux/kconfig.h>
#if !IS_ENABLED(CONFIG_VIDEOBUF2_V4L2)
#error legacy-video requires real CONFIG_VIDEOBUF2_V4L2 support
#endif
#include <linux/dma-mapping.h>
#include <linux/qcom-dma-mapping.h>
#include <linux/qcom-iommu-util.h>
#include <linux/soc/qcom/llcc-qcom.h>
#include <soc/qcom/of_common.h>
#include <linux/timekeeping.h>
#endif
