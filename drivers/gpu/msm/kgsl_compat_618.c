// SPDX-License-Identifier: GPL-2.0-only
/* Vendor clock debug helper KGSL calls (no vendor clk core here). */
#include <linux/clk.h>
#include <linux/clk/qcom-vendor.h>
#include <linux/regulator/consumer.h>

void qcom_clk_dump(struct clk *clk, struct regulator *regulator, bool calltrace)
{
}
