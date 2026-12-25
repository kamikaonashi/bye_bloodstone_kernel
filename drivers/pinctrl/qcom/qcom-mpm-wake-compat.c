// SPDX-License-Identifier: GPL-2.0-only
/* msm_gpio_mpm_wake_set() for the vendor audio and Bluetooth drivers */
#include <linux/bitmap.h>
#include <linux/err.h>
#include <linux/gpio/consumer.h>
#include <linux/gpio/driver.h>
#include <linux/interrupt.h>
#include <linux/of.h>
#include <linux/pinctrl/qcom-pinctrl.h>

#define MPM_WAKE_MAX_PINS	256
static DECLARE_BITMAP(mpm_wake_armed, MPM_WAKE_MAX_PINS);

int msm_gpio_mpm_wake_set(unsigned int gpio, bool enable)
{
	struct gpio_device *gdev;
	struct gpio_desc *desc;
	struct device_node *np;
	unsigned int hw = gpio;
	int base, irq;

	np = of_find_compatible_node(NULL, NULL, "qcom,sm6375-tlmm");
	if (!np)
		return -ENODEV;
	gdev = gpio_device_find_by_fwnode(of_fwnode_handle(np));
	of_node_put(np);
	if (!gdev)
		return -EPROBE_DEFER;

	base = gpio_device_get_base(gdev);
	if (base >= 0 && gpio >= base)
		hw = gpio - base;
	desc = gpio_device_get_desc(gdev, hw);
	irq = IS_ERR(desc) ? PTR_ERR(desc) : gpiod_to_irq(desc);
	gpio_device_put(gdev);
	if (irq < 0)
		return irq;

	if (hw >= MPM_WAKE_MAX_PINS)
		return enable ? enable_irq_wake(irq) : disable_irq_wake(irq);

	/* Callers also disable pins they never armed: keep the wake count balanced. */
	if (enable)
		return test_and_set_bit(hw, mpm_wake_armed) ? 0 : enable_irq_wake(irq);
	return test_and_clear_bit(hw, mpm_wake_armed) ? disable_irq_wake(irq) : 0;
}
EXPORT_SYMBOL(msm_gpio_mpm_wake_set);
