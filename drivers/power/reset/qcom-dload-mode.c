// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020, 2021 The Linux Foundation. All rights reserved.
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 *
 * Lets userspace pick where and how a crash dump is written.
 */

#include <linux/firmware/qcom/qcom_scm.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/panic_notifier.h>
#include <linux/platform_device.h>
#include <linux/reboot.h>
#include <linux/slab.h>
#include <linux/sysfs.h>
#include <soc/qcom/minidump.h>

enum qcom_download_mode {
	QCOM_DOWNLOAD_NODUMP    = 0x00,
	QCOM_DOWNLOAD_EDL       = 0x01,
	QCOM_DOWNLOAD_FULLDUMP  = 0x10,
	QCOM_DOWNLOAD_MINIDUMP  = 0x20,
};

#define QCOM_DOWNLOAD_BOTHDUMP \
	(QCOM_DOWNLOAD_FULLDUMP | QCOM_DOWNLOAD_MINIDUMP)

enum qcom_download_dest {
	QCOM_DOWNLOAD_DEST_UNKNOWN = -1,
	QCOM_DOWNLOAD_DEST_QPST = 0,
	QCOM_DOWNLOAD_DEST_EMMC = 2,
};

struct qcom_dload {
	struct notifier_block panic_nb;
	struct notifier_block reboot_nb;
	struct kobject kobj;

	bool in_panic;
	void __iomem *dload_dest_addr;
};

#define to_qcom_dload(o) container_of(o, struct qcom_dload, kobj)

static bool enable_dump =
	IS_ENABLED(CONFIG_POWER_RESET_QCOM_DOWNLOAD_MODE_DEFAULT);
static enum qcom_download_mode current_download_mode = QCOM_DOWNLOAD_NODUMP;
static enum qcom_download_mode dump_mode = QCOM_DOWNLOAD_BOTHDUMP;
static DEFINE_MUTEX(dump_mode_lock);

/* TCSR download-mode word, from the qcom,scm "qcom,dload-mode" property. */
static phys_addr_t dload_mode_addr;

static int set_download_mode(enum qcom_download_mode mode)
{
	int ret = 0;

	if ((mode & QCOM_DOWNLOAD_MINIDUMP) && !msm_minidump_enabled()) {
		mode &= ~QCOM_DOWNLOAD_MINIDUMP;
		pr_warn("Minidump not enabled.\n");
		if (!mode)
			return -ENODEV;
	}
	current_download_mode = mode;

	if (dload_mode_addr)
		ret = qcom_scm_io_writel(dload_mode_addr, mode);

	return ret;
}

static int get_download_mode(enum qcom_download_mode *mode)
{
	unsigned int val;
	int ret;

	if (!dload_mode_addr)
		return -ENODEV;

	ret = qcom_scm_io_readl(dload_mode_addr, &val);
	if (!ret)
		*mode = val & (QCOM_DOWNLOAD_FULLDUMP | QCOM_DOWNLOAD_MINIDUMP);

	return ret;
}
static void msm_enable_dump_mode(bool enable)
{
	if (enable)
		set_download_mode(dump_mode);
	else
		set_download_mode(QCOM_DOWNLOAD_NODUMP);
}

static void set_download_dest(struct qcom_dload *poweroff,
			      enum qcom_download_dest dest)
{
	if (poweroff->dload_dest_addr)
		__raw_writel(dest, poweroff->dload_dest_addr);
}

static enum qcom_download_dest get_download_dest(struct qcom_dload *poweroff)
{
	if (poweroff->dload_dest_addr)
		return __raw_readl(poweroff->dload_dest_addr);
	return QCOM_DOWNLOAD_DEST_UNKNOWN;
}

static int param_set_dload_enable(const char *val,
				  const struct kernel_param *kp)
{
	int ret;

	ret = param_set_bool(val, kp);
	if (ret)
		return ret;

	/* Re-arm/discard the download mode to reflect the new default. */
	msm_enable_dump_mode(enable_dump);

	return 0;
}
/* Named dload_enable: qcom_scm already owns the "download_mode" param. */
module_param_call(dload_enable, param_set_dload_enable, param_get_int,
		  &enable_dump, 0644);

/* interface for exporting attributes */
struct reset_attribute {
	struct attribute attr;
	ssize_t (*show)(struct kobject *kobj, struct attribute *attr,
			char *buf);
	ssize_t (*store)(struct kobject *kobj, struct attribute *attr,
			 const char *buf, size_t count);
};

#define to_reset_attr(_attr) \
	container_of(_attr, struct reset_attribute, attr)

static ssize_t attr_show(struct kobject *kobj, struct attribute *attr,
			 char *buf)
{
	struct reset_attribute *reset_attr = to_reset_attr(attr);
	ssize_t ret = -EIO;

	if (reset_attr->show)
		ret = reset_attr->show(kobj, attr, buf);

	return ret;
}

static ssize_t attr_store(struct kobject *kobj, struct attribute *attr,
			  const char *buf, size_t count)
{
	struct reset_attribute *reset_attr = to_reset_attr(attr);
	ssize_t ret = -EIO;

	if (reset_attr->store)
		ret = reset_attr->store(kobj, attr, buf, count);

	return ret;
}

static const struct sysfs_ops reset_sysfs_ops = {
	.show	= attr_show,
	.store	= attr_store,
};

static struct kobj_type qcom_dload_kobj_type = {
	.sysfs_ops = &reset_sysfs_ops,
};

static ssize_t emmc_dload_show(struct kobject *kobj,
			       struct attribute *this, char *buf)
{
	struct qcom_dload *poweroff = to_qcom_dload(kobj);

	if (!poweroff->dload_dest_addr)
		return -ENODEV;

	return scnprintf(buf, PAGE_SIZE, "%u\n",
			 get_download_dest(poweroff) == QCOM_DOWNLOAD_DEST_EMMC);
}

static ssize_t emmc_dload_store(struct kobject *kobj,
				struct attribute *this,
				const char *buf, size_t count)
{
	bool enabled;
	int ret;
	struct qcom_dload *poweroff = to_qcom_dload(kobj);

	if (!poweroff->dload_dest_addr)
		return -ENODEV;

	ret = kstrtobool(buf, &enabled);
	if (ret < 0)
		return ret;

	mutex_lock(&dump_mode_lock);
	if (enabled)
		set_download_dest(poweroff, QCOM_DOWNLOAD_DEST_EMMC);
	else
		set_download_dest(poweroff, QCOM_DOWNLOAD_DEST_QPST);
	mutex_unlock(&dump_mode_lock);

	return count;
}
static struct reset_attribute attr_emmc_dload = __ATTR_RW(emmc_dload);

static ssize_t dload_mode_show(struct kobject *kobj,
			       struct attribute *this, char *buf)
{
	const char *mode;

	if (dump_mode == QCOM_DOWNLOAD_FULLDUMP)
		mode = "full";
	else if (dump_mode == QCOM_DOWNLOAD_MINIDUMP)
		mode = "mini";
	else if (dump_mode == QCOM_DOWNLOAD_BOTHDUMP)
		mode = "both";
	else
		mode = "unknown";

	return scnprintf(buf, PAGE_SIZE, "DLOAD dump type: %s\n", mode);
}

static ssize_t dload_mode_store(struct kobject *kobj,
				struct attribute *this,
				const char *buf, size_t count)
{
	enum qcom_download_mode mode;
	int ret;

	if (sysfs_streq(buf, "full"))
		mode = QCOM_DOWNLOAD_FULLDUMP;
	else if (sysfs_streq(buf, "mini"))
		mode = QCOM_DOWNLOAD_MINIDUMP;
	else if (sysfs_streq(buf, "both"))
		mode = QCOM_DOWNLOAD_BOTHDUMP;
	else {
		pr_err("Invalid dump mode request...\n");
		pr_err("Supported dumps: 'full', 'mini', or 'both'\n");
		return -EINVAL;
	}

	mutex_lock(&dump_mode_lock);
	dump_mode = mode;
	ret = set_download_mode(mode);
	mutex_unlock(&dump_mode_lock);

	return ret ?: count;
}
static struct reset_attribute attr_dload_mode = __ATTR_RW(dload_mode);

static struct attribute *qcom_dload_attrs[] = {
	&attr_emmc_dload.attr,
	&attr_dload_mode.attr,
	NULL
};
static struct attribute_group qcom_dload_attr_group = {
	.attrs = qcom_dload_attrs,
};

static int qcom_dload_panic(struct notifier_block *this, unsigned long event,
			    void *ptr)
{
	struct qcom_dload *poweroff = container_of(this, struct qcom_dload,
						   panic_nb);

	poweroff->in_panic = true;
	if (enable_dump)
		msm_enable_dump_mode(true);

	return NOTIFY_OK;
}

static int qcom_dload_reboot(struct notifier_block *this, unsigned long event,
			     void *ptr)
{
	char *cmd = ptr;
	struct qcom_dload *poweroff = container_of(this, struct qcom_dload,
						   reboot_nb);

	/* Clean shutdown/reboot: discard the download mode for normal boot. */
	if (!poweroff->in_panic)
		set_download_mode(QCOM_DOWNLOAD_NODUMP);

	if (cmd && !strcmp(cmd, "qcom_dload"))
		msm_enable_dump_mode(true);

	if (current_download_mode != QCOM_DOWNLOAD_NODUMP)
		reboot_mode = REBOOT_WARM;

	return NOTIFY_OK;
}

static void __iomem *map_prop_mem(const char *propname)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, propname);
	void __iomem *addr;

	if (!np) {
		pr_err("Unable to find DT property: %s\n", propname);
		return NULL;
	}

	addr = of_iomap(np, 0);
	of_node_put(np);
	if (!addr)
		pr_err("Unable to map memory for DT property: %s\n", propname);
	return addr;
}

/*
 * The download-mode word lives in TCSR, described by the qcom,scm node's
 * "qcom,dload-mode" phandle+offset (the same source the upstream qcom_scm
 * driver uses).  Read it here so this driver can arm/disarm the same word.
 */
static int qcom_dload_find_mode_addr(phys_addr_t *addr)
{
	struct device_node *np;
	struct device_node *tcsr;
	struct resource res;
	u32 offset;
	int ret;

	np = of_find_compatible_node(NULL, NULL, "qcom,scm");
	if (!np)
		return -ENODEV;

	tcsr = of_parse_phandle(np, "qcom,dload-mode", 0);
	if (!tcsr) {
		of_node_put(np);
		return -ENODEV;
	}

	ret = of_address_to_resource(tcsr, 0, &res);
	of_node_put(tcsr);
	if (ret) {
		of_node_put(np);
		return ret;
	}

	ret = of_property_read_u32_index(np, "qcom,dload-mode", 1, &offset);
	of_node_put(np);
	if (ret < 0)
		return ret;

	*addr = res.start + offset;
	return 0;
}

static int qcom_dload_probe(struct platform_device *pdev)
{
	struct qcom_dload *poweroff;
	enum qcom_download_mode mode;
	phys_addr_t mode_addr;
	int ret;

	poweroff = devm_kzalloc(&pdev->dev, sizeof(*poweroff), GFP_KERNEL);
	if (!poweroff)
		return -ENOMEM;

	ret = kobject_init_and_add(&poweroff->kobj, &qcom_dload_kobj_type,
				   kernel_kobj, "dload");
	if (ret) {
		pr_err("%s: Error in creation kobject_add\n", __func__);
		kobject_put(&poweroff->kobj);
		return ret;
	}

	ret = sysfs_create_group(&poweroff->kobj, &qcom_dload_attr_group);
	if (ret) {
		pr_err("%s: Error in creation sysfs_create_group\n", __func__);
		kobject_del(&poweroff->kobj);
		return ret;
	}

	poweroff->dload_dest_addr = map_prop_mem("qcom,msm-imem-dload-type");

	ret = qcom_dload_find_mode_addr(&mode_addr);
	if (ret < 0) {
		pr_warn("%s: no TCSR download-mode address (%d)\n",
			__func__, ret);
	} else {
		dload_mode_addr = mode_addr;
		if (!get_download_mode(&mode))
			dump_mode = mode;
	}

	msm_enable_dump_mode(enable_dump);

	poweroff->panic_nb.notifier_call = qcom_dload_panic;
	poweroff->panic_nb.priority = INT_MAX;
	atomic_notifier_chain_register(&panic_notifier_list,
				       &poweroff->panic_nb);

	poweroff->reboot_nb.notifier_call = qcom_dload_reboot;
	poweroff->reboot_nb.priority = 255;
	register_reboot_notifier(&poweroff->reboot_nb);

	platform_set_drvdata(pdev, poweroff);

	return 0;
}

static void qcom_dload_remove(struct platform_device *pdev)
{
	struct qcom_dload *poweroff = platform_get_drvdata(pdev);

	atomic_notifier_chain_unregister(&panic_notifier_list,
					 &poweroff->panic_nb);
	unregister_reboot_notifier(&poweroff->reboot_nb);

	if (poweroff->dload_dest_addr)
		iounmap(poweroff->dload_dest_addr);
}

static const struct of_device_id of_qcom_dload_match[] = {
	{ .compatible = "qcom,dload-mode", },
	{},
};
MODULE_DEVICE_TABLE(of, of_qcom_dload_match);

static struct platform_driver qcom_dload_driver = {
	.probe = qcom_dload_probe,
	.remove = qcom_dload_remove,
	.driver = {
		.name = "qcom-dload-mode",
		.of_match_table = of_match_ptr(of_qcom_dload_match),
	},
};

static int __init qcom_dload_driver_init(void)
{
	return platform_driver_register(&qcom_dload_driver);
}
fs_initcall(qcom_dload_driver_init);

MODULE_DESCRIPTION("MSM Download Mode Driver");
MODULE_LICENSE("GPL v2");
