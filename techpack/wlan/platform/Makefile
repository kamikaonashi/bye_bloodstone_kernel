WLAN_PLATFORM_ROOT := $(srctree)/techpack/wlan/platform
export WLAN_PLATFORM_ROOT
subdir-ccflags-y += -I$(WLAN_PLATFORM_ROOT)/inc -I$(WLAN_PLATFORM_ROOT)/cnss_utils
obj-y += cnss_utils/
obj-$(CONFIG_CNSS_GENL) += cnss_genl/
obj-$(CONFIG_WCNSS_MEM_PRE_ALLOC) += cnss_prealloc/
obj-$(CONFIG_ICNSS2) += icnss2/
