// SPDX-License-Identifier: GPL-2.0-only
#include <linux/delay.h>
#include <linux/platform_device.h>
#include <linux/crypto-qti-common.h>
#include <ufs/ufshcd-crypto-qti.h>
#include "ufshcd-pltfrm.h"
#include "ufs-qcom.h"

#define QCOM_ICE_REG_VERSION			0x0008
#define QCOM_ICE_REG_BIST_STATUS		0x0070
#define QCOM_ICE_REG_ADVANCED_CONTROL		0x1000
#define QCOM_ICE_BIST_STATUS_MASK		0xF0000000

static u32 qti_ice_readl(struct ufs_qcom_host *host, u32 reg)
{
	return readl(host->ice_mmio + reg);
}

static void qti_ice_writel(struct ufs_qcom_host *host, u32 val, u32 reg)
{
	writel(val, host->ice_mmio + reg);
}

int ufs_qcom_qti_ice_init(struct ufs_qcom_host *host)
{
	struct ufs_hba *hba = host->hba;
	struct device *dev = hba->dev;
	struct platform_device *pdev = to_platform_device(dev);
	struct resource *res;
	u32 v;

	if (!(ufshcd_readl(hba, REG_CONTROLLER_CAPABILITIES) & MASK_CRYPTO_SUPPORT))
		return 0;

	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ufs_ice");
	if (!res)
		goto disable;
	host->ice_mmio = devm_ioremap_resource(dev, res);
	if (IS_ERR(host->ice_mmio))
		return PTR_ERR(host->ice_mmio);

	res = platform_get_resource_byname(pdev, IORESOURCE_MEM, "ufs_ice_hwkm");
	if (!res)
		goto disable;
	host->ice_hwkm_mmio = devm_ioremap_resource(dev, res);
	if (IS_ERR(host->ice_hwkm_mmio))
		return PTR_ERR(host->ice_hwkm_mmio);

	v = qti_ice_readl(host, QCOM_ICE_REG_VERSION);
	if ((v >> 24) < 3) {
		dev_warn(dev, "unsupported ICE v%u.%u.%u\n", v >> 24, (v >> 16) & 0xff, v & 0xffff);
		goto disable;
	}
	dev_info(dev, "QTI ICE v%u.%u.%u (HWKM v1, wrapped keys)\n",
		 v >> 24, (v >> 16) & 0xff, v & 0xffff);

	hba->caps |= UFSHCD_CAP_CRYPTO;
	hba->quirks |= UFSHCD_QUIRK_CUSTOM_CRYPTO_PROFILE;
	return ufshcd_qti_hba_init_crypto_capabilities(hba);

disable:
	dev_warn(dev, "QTI ICE registers missing, inline encryption disabled\n");
	hba->caps &= ~UFSHCD_CAP_CRYPTO;
	return 0;
}

int ufs_qcom_qti_ice_resume(struct ufs_qcom_host *host)
{
	int count;
	u32 reg = 0;

	if (!(host->hba->caps & UFSHCD_CAP_CRYPTO))
		return 0;

	/* Poll until all BIST bits are reset */
	for (count = 0; count < 100; count++) {
		reg = qti_ice_readl(host, QCOM_ICE_REG_BIST_STATUS);
		if (!(reg & QCOM_ICE_BIST_STATUS_MASK))
			return 0;
		udelay(50);
	}
	dev_err(host->hba->dev, "ICE BIST status error (0x%x)\n", reg);
	return -ETIMEDOUT;
}

int ufs_qcom_qti_ice_enable(struct ufs_qcom_host *host)
{
	u32 regval;

	if (!(host->hba->caps & UFSHCD_CAP_CRYPTO))
		return 0;

	/* low power mode: [3]-E */
	regval = qti_ice_readl(host, QCOM_ICE_REG_ADVANCED_CONTROL);
	regval |= 0xF000;
	qti_ice_writel(host, regval, QCOM_ICE_REG_ADVANCED_CONTROL);

	/* ICE optimizations (HPG: delay around the write) */
	regval = qti_ice_readl(host, QCOM_ICE_REG_ADVANCED_CONTROL);
	regval |= 0xD80F100;
	udelay(5);
	qti_ice_writel(host, regval, QCOM_ICE_REG_ADVANCED_CONTROL);
	udelay(5);

	return ufs_qcom_qti_ice_resume(host);
}

void ufs_qcom_qti_ice_disable(struct ufs_qcom_host *host)
{
	if (host->hba->caps & UFSHCD_CAP_CRYPTO)
		crypto_qti_disable();
}
