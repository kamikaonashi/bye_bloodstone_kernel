/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * w1-gpio interface to platform code.
 *
 * This header was dropped from mainline when the w1-gpio master was converted
 * to the gpiod-only "w1_gpio_ddata" layout.  The Xiaomi moonstone fork of
 * w1-gpio still uses the legacy platform-data layout, so carry the 6.1 struct
 * here (identical to include/linux/w1-gpio.h of the 6.1 tree).
 */
#ifndef _LINUX_W1_GPIO_H
#define _LINUX_W1_GPIO_H

struct gpio_desc;

/**
 * struct w1_gpio_platform_data - Platform-dependent data for w1-gpio
 */
struct w1_gpio_platform_data {
	struct gpio_desc *gpiod;
	struct gpio_desc *pullup_gpiod;
	void (*enable_external_pullup)(int enable);
	unsigned int pullup_duration;
};

#endif /* _LINUX_W1_GPIO_H */
