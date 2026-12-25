subdir-ccflags-y += -include $(srctree)/techpack/wlan/compat.h
# Legacy qcacld/qdf (6.1-era) code predates newer clang diagnostics. The
# trailing payloads are declared as one-element arrays (sound: allocations add
# the variable length to sizeof()) and the old ol/htt code mixes the A_STATUS
# and QDF_STATUS enums (intentional; both map error/success the same way).
# Suppress these rather than rewriting hundreds of structs/call sites.
subdir-ccflags-y += -Wno-array-bounds -Wno-implicit-enum-enum-cast
obj-y += platform/
obj-$(CONFIG_QCA_CLD_WLAN) += qcacld-3.0/
