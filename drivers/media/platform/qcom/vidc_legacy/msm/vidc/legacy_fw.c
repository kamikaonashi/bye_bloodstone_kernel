// SPDX-License-Identifier: GPL-2.0-only
/* 6.1 PAS/MDT transport; legacy HFI packetization stays untouched. */
#include <linux/firmware.h>
#include <linux/io.h>
#include <linux/of_address.h>
#include <linux/pm_wakeup.h>
#include <linux/firmware/qcom/qcom_pas.h>
#include <linux/soc/qcom/mdt_loader.h>
#include "legacy_fw.h"

void *legacy_venus_load(struct platform_device *pdev, const char *name)
{
	const struct firmware *fw = NULL;
	struct device_node *np;
	struct resource res;
	struct wakeup_source *ws;
	void *va = NULL;
	char filename[128];
	u32 pas;
	ssize_t size;
	int rc, len;
	size_t name_len;

	if (!name || !*name)
		return ERR_PTR(-EINVAL);
	name_len = strlen(name);
	len = snprintf(filename, sizeof(filename), "%s%s", name,
		name_len >= 4 && (!strcmp(name + name_len - 4, ".mdt") ||
		!strcmp(name + name_len - 4, ".mbn")) ? "" : ".mdt");
	if (len >= sizeof(filename))
		return ERR_PTR(-ENAMETOOLONG);
	rc = of_property_read_u32(pdev->dev.of_node, "pas-id", &pas);
	if (rc || pas != 9)
		return ERR_PTR(rc ?: -EINVAL);
	np = of_parse_phandle(pdev->dev.of_node, "memory-region", 0);
	if (!np)
		return ERR_PTR(-EINVAL);
	rc = of_address_to_resource(np, 0, &res);
	of_node_put(np);
	if (rc)
		return ERR_PTR(rc);

	ws = wakeup_source_register(&pdev->dev, "legacy-venus-fw");
	if (!ws)
		return ERR_PTR(-ENOMEM);
	__pm_stay_awake(ws);
	rc = request_firmware(&fw, filename, &pdev->dev);
	if (rc)
		goto out;
	size = qcom_mdt_get_size(fw);
	if (size <= 0 || size > resource_size(&res)) {
		rc = -EFBIG;
		goto out;
	}
	va = memremap(res.start, resource_size(&res), MEMREMAP_WC);
	if (!va) {
		rc = -ENOMEM;
		goto out;
	}
	rc = qcom_mdt_load(&pdev->dev, fw, filename, pas, va,
		res.start, resource_size(&res), NULL);
	if (!rc)
		rc = qcom_pas_auth_and_reset(pas);
	if (rc) {
		/* Release a partially initialized PAS transaction, never bypass auth. */
		qcom_pas_shutdown(pas);
		goto out;
	}
	dev_info(&pdev->dev, "legacy venus firmware %s loaded at %pa (%zd bytes), PAS %u\n",
		filename, &res.start, size, pas);
out:
	if (va)
		memunmap(va);
	release_firmware(fw);
	__pm_relax(ws);
	wakeup_source_unregister(ws);
	if (rc)
		dev_err(&pdev->dev, "legacy venus firmware %s failed: %d\n", filename, rc);
	return rc ? ERR_PTR(rc) : (void *)(unsigned long)pas;
}

int legacy_venus_shutdown(void *cookie)
{
	int rc = qcom_pas_shutdown((unsigned long)cookie);

	if (rc)
		pr_err("legacy venus PAS shutdown failed: %d\n", rc);
	return rc;
}
