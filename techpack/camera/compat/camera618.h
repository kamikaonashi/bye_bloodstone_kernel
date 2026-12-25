/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CAMERA618_H
#define _CAMERA618_H
#include <linux/gpio.h>
#include <linux/of_gpio.h>
#include <linux/pinctrl/consumer.h>
#include <linux/vmalloc.h>

/* Removed bulk integer-GPIO helpers; keep the vendor DT index contract. */
struct gpio {
	unsigned int gpio;
	unsigned long flags;
	const char *label;
};

static inline int of_gpio_count(const struct device_node *np)
{
	return of_count_phandle_with_args(np, "gpios", "#gpio-cells");
}

static inline int of_get_gpio(const struct device_node *np, int index)
{
	return of_get_named_gpio(np, "gpios", index);
}

static inline void gpio_free_array(const struct gpio *array, size_t num)
{
	while (num--)
		gpio_free(array[num].gpio);
}
#endif
