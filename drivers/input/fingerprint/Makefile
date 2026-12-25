# SPDX-License-Identifier: GPL-2.0-only
#
# Makefile for the fingerprint drivers.
#
# The Goodix driver is the 5.4 gf_spi + platform + netlink trio folded into
# one object, goodix_fp (the pieces only exchange symbols between themselves).
#

obj-$(CONFIG_FINGERPRINT_FPC1020)	+= fpc1020_platform_tee.o
obj-$(CONFIG_FINGERPRINT_GOODIX)	+= goodix_fp.o
goodix_fp-y := gf_spi.o platform.o netlink.o
