/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * xm_power_supply_ext.h
 *
 * Local fallbacks for the Xiaomi 5.4 power_supply ABI extensions that the stock
 * Linux 6.1 include/linux/power_supply.h / include/linux/qti_power_supply.h do
 * NOT carry.
 *
 * The exact same additions are provided for the kernel tree in
 * KERNEL-CHANGES.patch (power_supply.h + power_supply_sysfs.c). When the kernel
 * has been patched, POWER_SUPPLY_PROP_QUICK_CHARGE_TYPE is an enum member and
 * this header compiles out its fallbacks so the kernel's definitions win. On an
 * unpatched tree this header supplies the missing enum values so the modules
 * still build (and keep identical numeric values to 5.4).
 */

#ifndef _XM_POWER_SUPPLY_EXT_H
#define _XM_POWER_SUPPLY_EXT_H

#include <linux/power_supply.h>

#ifndef POWER_SUPPLY_HAS_XM_PROPS

/*
 * enum power_supply_type additions (5.4 values 13..17).
 * POWER_SUPPLY_TYPE_BATT_VERIFY is gated on CONFIG_BUILD_QGKI upstream but the
 * ds28e16/slg drivers use it unconditionally, so provide it here too.
 */
enum {
	POWER_SUPPLY_TYPE_USB_HVDCP = 13,
	POWER_SUPPLY_TYPE_USB_HVDCP_3,
	POWER_SUPPLY_TYPE_USB_HVDCP_3P5,
	POWER_SUPPLY_TYPE_USB_FLOAT,
	POWER_SUPPLY_TYPE_BATT_VERIFY,
};

enum power_supply_quick_charge_type {
	QUICK_CHARGE_NORMAL = 0,	/* Charging Power <= 10W */
	QUICK_CHARGE_FAST,		/* 10W < Charging Power <= 20W */
	QUICK_CHARGE_FLASH,		/* 20W < Charging Power <= 30W */
	QUICK_CHARGE_TURBE,		/* 30W < Charging Power <= 50W */
	QUICK_CHARGE_SUPER,		/* Charging Power > 50W */
	QUICK_CHARGE_MAX,
};

enum power_supply_tx_adapter_type {
	ADAPTER_NONE = 0,
	ADAPTER_SDP,
	ADAPTER_CDP,
	ADAPTER_DCP,
	ADAPTER_OCP,
	ADAPTER_QC2,
	ADAPTER_QC3,
	ADAPTER_PD,
	ADAPTER_AUTH_FAILED,
	ADAPTER_PRIVATE_QC3,
	ADAPTER_PRIVATE_PD,
	ADAPTER_CAR_POWER,
	ADAPTER_PRIVATE_PD_40W,
	ADAPTER_VOICE_BOX,
	ADAPTER_PRIVATE_PD_50W,
};

#endif /* POWER_SUPPLY_HAS_XM_PROPS */

/*
 * struct quick_charge lives in include/linux/qti_power_supply.h on 5.4. The 6.1
 * qti_power_supply.h replaced it with enum mmi_qc3p_power, so define it locally
 * (it is only consumed by xm_bq25890_charger).
 */
#ifndef _XM_QUICK_CHARGE_DEFINED
#define _XM_QUICK_CHARGE_DEFINED
struct quick_charge {
	enum power_supply_type adap_type;
	enum power_supply_quick_charge_type adap_cap;
};
#endif

#endif /* _XM_POWER_SUPPLY_EXT_H */
