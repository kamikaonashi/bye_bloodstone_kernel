// SPDX-License-Identifier: GPL-2.0-only
/*
 * moonstone fast charge controls, ported from the 5.4 kernel:
 *  - /sys/kernel/fast_charge/force_fast_charge (Chad Froebel, engstk)
 *  - /sys/kernel/fastchgtoggle/{mode,thermals} (KamiKaonashi)
 * Built as one module on 6.1; the symbols are exported for the charger
 * and PD policy modules. The 5.4 "ffc=" boot option is the module
 * parameter xm_fastchg.ffc now.
 */
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/power_supply.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <misc/fastchg.h>
#include <misc/fastchgtoggle.h>

int force_fast_charge;
EXPORT_SYMBOL_GPL(force_fast_charge);
module_param_named(ffc, force_fast_charge, int, 0444);
MODULE_PARM_DESC(ffc, "force fast charge at boot (0/1)");

int fast_chg_mode = FAST_CHARGE_30W;
EXPORT_SYMBOL_GPL(fast_chg_mode);
bool thermal_boost_enabled;
EXPORT_SYMBOL_GPL(thermal_boost_enabled);

int fast_chg_get_mode(void)
{
	return fast_chg_mode;
}
EXPORT_SYMBOL_GPL(fast_chg_get_mode);

bool thermal_boost_allowed(void)
{
	return thermal_boost_enabled;
}
EXPORT_SYMBOL_GPL(thermal_boost_allowed);

/*
 * Charging state shared by the charger (bq25890), the charger manager and
 * the PD policy manager. On 5.4 these lived in the built-in charger drivers;
 * as modules they would form a dependency loop, so they live here.
 */
int input_suspend_flag;
EXPORT_SYMBOL_GPL(input_suspend_flag);
int xm_is_stop_charge;
EXPORT_SYMBOL_GPL(xm_is_stop_charge);

int get_input_suspend_flag(void)
{
	return input_suspend_flag;
}
EXPORT_SYMBOL_GPL(get_input_suspend_flag);

int get_is_stop_charge(void)
{
	return xm_is_stop_charge;
}
EXPORT_SYMBOL_GPL(get_is_stop_charge);

/* /sys/kernel/fast_charge */
static ssize_t force_fast_charge_show(struct kobject *kobj,
				      struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", force_fast_charge);
}

static ssize_t force_fast_charge_store(struct kobject *kobj,
				       struct kobj_attribute *attr,
				       const char *buf, size_t count)
{
	int val;

	if (kstrtoint(buf, 10, &val) || val < 0 || val > 1)
		val = 0;
	force_fast_charge = val;
	return count;
}

static struct kobj_attribute force_fast_charge_attribute =
	__ATTR(force_fast_charge, 0664, force_fast_charge_show, force_fast_charge_store);

static struct attribute *force_fast_charge_attrs[] = {
	&force_fast_charge_attribute.attr,
	NULL,
};

static const struct attribute_group force_fast_charge_attr_group = {
	.attrs = force_fast_charge_attrs,
};

/* /sys/kernel/fastchgtoggle */
static ssize_t mode_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", fast_chg_mode);
}

static ssize_t mode_store(struct kobject *kobj, struct kobj_attribute *attr,
			  const char *buf, size_t count)
{
	int ret, val;

	ret = kstrtoint(buf, 10, &val);
	if (ret < 0)
		return ret;
	if (val >= FAST_CHARGE_8W && val <= FAST_CHARGE_30W)
		fast_chg_mode = val;
	return count;
}

static ssize_t thermals_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", thermal_boost_enabled ? 1 : 0);
}

static ssize_t thermals_store(struct kobject *kobj, struct kobj_attribute *attr,
			      const char *buf, size_t count)
{
	int ret, val;

	ret = kstrtoint(buf, 10, &val);
	if (ret < 0)
		return ret;
	thermal_boost_enabled = (val != 0);
	return count;
}

static struct kobj_attribute mode_attr = __ATTR(mode, 0664, mode_show, mode_store);
static struct kobj_attribute thermals_attr = __ATTR(thermals, 0664, thermals_show, thermals_store);

static struct attribute *toggle_attrs[] = {
	&mode_attr.attr,
	&thermals_attr.attr,
	NULL,
};

static const struct attribute_group toggle_attr_group = {
	.attrs = toggle_attrs,
};

static struct kobject *ffc_kobj, *toggle_kobj;

static int __init xm_fastchg_init(void)
{
	int ret;

	ffc_kobj = kobject_create_and_add("fast_charge", kernel_kobj);
	if (!ffc_kobj)
		return -ENOMEM;
	ret = sysfs_create_group(ffc_kobj, &force_fast_charge_attr_group);
	if (ret)
		goto put_ffc;

	toggle_kobj = kobject_create_and_add("fastchgtoggle", kernel_kobj);
	if (!toggle_kobj) {
		ret = -ENOMEM;
		goto put_ffc;
	}
	ret = sysfs_create_group(toggle_kobj, &toggle_attr_group);
	if (ret)
		goto put_toggle;

	pr_info("Fast Charge Mode initialized\n");
	return 0;

put_toggle:
	kobject_put(toggle_kobj);
put_ffc:
	kobject_put(ffc_kobj);
	return ret;
}

static void __exit xm_fastchg_exit(void)
{
	kobject_put(toggle_kobj);
	kobject_put(ffc_kobj);
}

module_init(xm_fastchg_init);
module_exit(xm_fastchg_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KamiKaonashi");
MODULE_DESCRIPTION("moonstone fast charge controls");
