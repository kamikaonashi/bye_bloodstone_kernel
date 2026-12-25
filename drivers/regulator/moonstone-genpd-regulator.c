// SPDX-License-Identifier: GPL-2.0-only
/*
 * Expose a generic power domain (e.g. a GDSC registered by
 * an upstream clock controller as genpd) as a regulator, for vendor drivers
 * (KGSL) written against the vendor "qcom,gdsc" regulator API.
 *
 * Each instance is a platform device attached to exactly one power domain;
 * enable/disable map to runtime PM get/put on that device.  The regulator
 * core sends the usual REGULATOR_EVENT_* notifications to consumers.
 */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/machine.h>
#include <linux/regulator/of_regulator.h>

struct genpd_reg {
	struct regulator_desc desc;
	struct device *dev;
	u32 parent_min;		/* moonstone,parent-min-level: rail floor while on */
	unsigned int mode;
	bool on;
};

static int genpd_reg_enable(struct regulator_dev *rdev)
{
	struct genpd_reg *gr = rdev_get_drvdata(rdev);
	int ret;

	/*
	 * Vendor clock drivers voted the rail level (vdd_class) for the PLLs
	 * behind this block; upstream ones do not, so hold a floor instead.
	 */
	if (gr->parent_min && rdev->supply) {
		ret = regulator_set_supply_voltage_locked(rdev, gr->parent_min,
							  INT_MAX);
		if (ret)
			return ret;
	}
	ret = pm_runtime_resume_and_get(gr->dev);
	if (!ret)
		gr->on = true;
	return ret;
}

static int genpd_reg_disable(struct regulator_dev *rdev)
{
	struct genpd_reg *gr = rdev_get_drvdata(rdev);

	int ret;

	gr->on = false;
	ret = pm_runtime_put_sync(gr->dev) < 0 ? -EIO : 0;
	if (gr->parent_min && rdev->supply)
		regulator_set_supply_voltage_locked(rdev, 0, INT_MAX);
	return ret;
}

static int genpd_reg_is_enabled(struct regulator_dev *rdev)
{
	struct genpd_reg *gr = rdev_get_drvdata(rdev);

	return gr->on;
}

/*
 * Vendor GDSC regulators: REGULATOR_MODE_FAST hands the domain to hardware
 * control (e.g. vidc after the Venus firmware is up), NORMAL takes it back.
 * Domains without a hardware trigger simply stay in software mode.
 */
static int genpd_reg_set_mode(struct regulator_dev *rdev, unsigned int mode)
{
	struct genpd_reg *gr = rdev_get_drvdata(rdev);
	int ret;

	if (mode != REGULATOR_MODE_FAST && mode != REGULATOR_MODE_NORMAL)
		return -EINVAL;
	ret = dev_pm_genpd_set_hwmode(gr->dev, mode == REGULATOR_MODE_FAST);
	if (ret == -EOPNOTSUPP)
		ret = 0;
	if (!ret)
		gr->mode = mode;
	return ret;
}

static unsigned int genpd_reg_get_mode(struct regulator_dev *rdev)
{
	struct genpd_reg *gr = rdev_get_drvdata(rdev);

	return gr->mode ?: REGULATOR_MODE_NORMAL;
}

static const struct regulator_ops genpd_reg_ops = {
	.enable = genpd_reg_enable,
	.disable = genpd_reg_disable,
	.is_enabled = genpd_reg_is_enabled,
	.set_mode = genpd_reg_set_mode,
	.get_mode = genpd_reg_get_mode,
};

static int genpd_reg_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct regulator_config cfg = { };
	struct regulator_init_data *init;
	struct regulator_dev *rdev;
	struct genpd_reg *gr;
	struct device_node *sup_np;
	struct device_link *link;

	if (!dev->pm_domain)
		return dev_err_probe(dev, -EPROBE_DEFER, "no power domain attached\n");

	gr = devm_kzalloc(dev, sizeof(*gr), GFP_KERNEL);
	if (!gr)
		return -ENOMEM;
	gr->dev = dev;

	init = of_get_regulator_init_data(dev, dev->of_node, &gr->desc);
	if (!init)
		return -ENOMEM;

	gr->desc.name = init->constraints.name ?: dev_name(dev);
	init->constraints.valid_ops_mask |= REGULATOR_CHANGE_MODE;
	init->constraints.valid_modes_mask |= REGULATOR_MODE_NORMAL |
					      REGULATOR_MODE_FAST;
	gr->desc.type = REGULATOR_VOLTAGE;
	gr->desc.owner = THIS_MODULE;
	gr->desc.ops = &genpd_reg_ops;
	/* the vendor GDSC regulators chain to their rail via parent-supply */
	if (of_property_present(dev->of_node, "parent-supply"))
		gr->desc.supply_name = "parent";
	of_property_read_u32(dev->of_node, "moonstone,parent-min-level", &gr->parent_min);

	/*
	 * moonstone,pm-supplier: a device in the same power domain whose state
	 * is lost when the domain powers off and that is only restored by its
	 * own runtime resume (the GPU SMMU in GPU CX: KGSL powers CX through
	 * this regulator, so without the link the SMMU stays runtime-suspended
	 * with reset registers while the GPU runs -> garbage GPU page faults).
	 * A PM-runtime device link resumes it before the domain user and lets
	 * it suspend afterwards.
	 */
	sup_np = of_parse_phandle(dev->of_node, "moonstone,pm-supplier", 0);
	if (sup_np) {
		struct platform_device *sup = of_find_device_by_node(sup_np);

		of_node_put(sup_np);
		if (!sup || !sup->dev.driver) {
			if (sup)
				put_device(&sup->dev);
			return dev_err_probe(dev, -EPROBE_DEFER, "pm-supplier not ready\n");
		}
		link = device_link_add(dev, &sup->dev, DL_FLAG_PM_RUNTIME |
				       DL_FLAG_AUTOREMOVE_CONSUMER);
		put_device(&sup->dev);
		if (!link)
			return dev_err_probe(dev, -EINVAL, "pm-supplier link failed\n");
	}

	devm_pm_runtime_enable(dev);

	cfg.dev = dev;
	cfg.init_data = init;
	cfg.driver_data = gr;
	cfg.of_node = dev->of_node;

	rdev = devm_regulator_register(dev, &gr->desc, &cfg);
	if (IS_ERR(rdev))
		return dev_err_probe(dev, PTR_ERR(rdev), "register failed\n");

	return 0;
}

/*
 * The domain is owned by the consumer's runtime PM (KGSL holds the GX rail
 * only while the GPU runs).  Mark the device as wakeup path so genpd leaves a
 * GENPD_FLAG_ACTIVE_WAKEUP domain alone across system suspend: otherwise
 * genpd_resume_noirq() powers GX on without its rail ("gpu_gx_gdsc status
 * stuck at 'off'").  No effect on domains without that flag.
 */
static int genpd_reg_suspend(struct device *dev)
{
	device_set_wakeup_path(dev);
	return 0;
}

static const struct dev_pm_ops genpd_reg_pm_ops = {
	SYSTEM_SLEEP_PM_OPS(genpd_reg_suspend, NULL)
};

static const struct of_device_id genpd_reg_match[] = {
	{ .compatible = "moonstone,genpd-regulator" },
	{ }
};

static struct platform_driver genpd_reg_driver = {
	.probe = genpd_reg_probe,
	.driver = {
		.name = "moonstone-genpd-regulator",
		.pm = pm_sleep_ptr(&genpd_reg_pm_ops),
		.of_match_table = genpd_reg_match,
	},
};
module_platform_driver(genpd_reg_driver);

MODULE_DESCRIPTION("power domain exposed as a regulator");
MODULE_LICENSE("GPL");
