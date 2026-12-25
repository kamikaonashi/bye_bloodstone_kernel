# SPDX-License-Identifier: GPL-2.0-only
# Private 6.1 binding IDs apply only to this retained vendor DT.
DTC_INCLUDE := $(src)/include
DTC_FLAGS_blair-moonstone-base += -@
DTC_FLAGS_blair-moonstone-m1-overlay += -@
dtb-y += blair-moonstone-base.dtb
# An overlay is a plain FDT blob at this stage; k618/mkimages-m1.sh packs it
# into the dtbo image with mkdtboimg.
dtb-y += blair-moonstone-m1-overlay.dtb
