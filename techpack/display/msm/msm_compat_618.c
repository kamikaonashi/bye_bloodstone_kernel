// SPDX-License-Identifier: GPL-2.0-only
#include <linux/device.h>
#include <linux/errno.h>
#include <linux/iommu.h>
#include <linux/ioport.h>
#include <linux/qcom-iommu-util.h>
#include <linux/pinctrl/qcom-pinctrl.h>
#include <linux/soc/qcom/spmi-pmic-arb.h>

int qcom_iommu_sid_switch(struct device *dev, enum sid_switch_direction dir)
{
	return 0;
}

int qcom_iommu_enable_s1_translation(struct iommu_domain *domain)
{
	return 0;
}

bool msm_gpio_get_pin_address(unsigned int gpio, struct resource *res)
{
	return false;
}

int spmi_pmic_arb_map_address(const struct device *dev, u32 spmi_address,
			      struct resource *res_out)
{
	return -ENODEV;
}
