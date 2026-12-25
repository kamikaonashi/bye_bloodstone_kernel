/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef LEGACY_FW_H
#define LEGACY_FW_H
#include <linux/platform_device.h>
void *legacy_venus_load(struct platform_device *pdev, const char *name);
int legacy_venus_shutdown(void *cookie);
#endif
