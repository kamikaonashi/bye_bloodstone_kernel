// SPDX-License-Identifier: GPL-2.0-only
/*
 * The vendor IOMMU API that KGSL
 * calls, implemented on the upstream arm-smmu driver instead of importing
 * the vendor arm-smmu stack.
 *
 * KGSL runs without per-process pagetables here (the GPU SMMU is not marked
 * qcom,adreno-smmu), so it only needs the context bank / ASID of its domain;
 * fault model, TLB-skip and secure VMID are accepted and ignored.
 */
#include <linux/io-pgtable.h>
#include <linux/iommu.h>
#include <linux/qcom-io-pgtable.h>
#include <linux/qcom-iommu-util.h>
#include <linux/scatterlist.h>

#include "arm-smmu.h"

static struct arm_smmu_domain *ms_to_smmu_domain(struct iommu_domain *dom)
{
	return container_of(dom, struct arm_smmu_domain, domain);
}

int qcom_iommu_get_context_bank_nr(struct iommu_domain *domain)
{
	return domain ? ms_to_smmu_domain(domain)->cfg.cbndx : -EINVAL;
}
EXPORT_SYMBOL_GPL(qcom_iommu_get_context_bank_nr);

int qcom_iommu_get_asid_nr(struct iommu_domain *domain)
{
	return domain ? ms_to_smmu_domain(domain)->cfg.asid : -EINVAL;
}
EXPORT_SYMBOL_GPL(qcom_iommu_get_asid_nr);

int qcom_iommu_get_mappings_configuration(struct iommu_domain *domain)
{
	if (!domain)
		return -EINVAL;
	if (domain->type == IOMMU_DOMAIN_IDENTITY)
		return QCOM_IOMMU_MAPPING_CONF_S1_BYPASS;
	/* Upstream iommu-dma, not the vendor fastmap/atomic allocator. */
	return 0;
}
EXPORT_SYMBOL_GPL(qcom_iommu_get_mappings_configuration);

int qcom_iommu_set_fault_model(struct iommu_domain *domain, int fault_model)
{
	return 0;
}
EXPORT_SYMBOL_GPL(qcom_iommu_set_fault_model);

int qcom_iommu_set_secure_vmid(struct iommu_domain *domain, enum vmid vmid)
{
	return -EOPNOTSUPP;
}
EXPORT_SYMBOL_GPL(qcom_iommu_set_secure_vmid);

int qcom_skip_tlb_management(struct device *dev, bool skip)
{
	return 0;
}
EXPORT_SYMBOL_GPL(qcom_skip_tlb_management);

/* qcom io-pgtable wrappers over the upstream ARM LPAE format */
struct io_pgtable_ops *qcom_alloc_io_pgtable_ops(enum io_pgtable_fmt fmt,
				struct qcom_io_pgtable_info *pgtbl_info,
				void *cookie)
{
	if (fmt == QCOM_ARM_64_LPAE_S1 || fmt == ARM_V8L_FAST)
		fmt = ARM_64_LPAE_S1;
	return alloc_io_pgtable_ops(fmt, &pgtbl_info->cfg, cookie);
}
EXPORT_SYMBOL_GPL(qcom_alloc_io_pgtable_ops);

void qcom_free_io_pgtable_ops(struct io_pgtable_ops *ops)
{
	free_io_pgtable_ops(ops);
}
EXPORT_SYMBOL_GPL(qcom_free_io_pgtable_ops);

int qcom_arm_lpae_map_sg(struct io_pgtable_ops *ops, unsigned long iova,
			 struct scatterlist *sg, unsigned int nents, int prot,
			 gfp_t gfp, size_t *mapped)
{
	struct scatterlist *s;
	unsigned int i;
	int ret = 0;

	*mapped = 0;
	for_each_sg(sg, s, nents, i) {
		size_t len = s->length, done = 0;

		ret = ops->map_pages(ops, iova + *mapped, sg_phys(s), PAGE_SIZE,
				     len >> PAGE_SHIFT, prot, gfp, &done);
		*mapped += done;
		if (ret || done != len)
			return ret ? ret : -ENOMEM;
	}
	return 0;
}
EXPORT_SYMBOL_GPL(qcom_arm_lpae_map_sg);

size_t qcom_arm_lpae_unmap_pages(struct io_pgtable_ops *ops, unsigned long iova,
				 size_t pgsize, size_t pgcount,
				 struct iommu_iotlb_gather *gather)
{
	return ops->unmap_pages(ops, iova, pgsize, pgcount, gather);
}
EXPORT_SYMBOL_GPL(qcom_arm_lpae_unmap_pages);
