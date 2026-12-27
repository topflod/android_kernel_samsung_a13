// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/module.h>

#include "camera/is-vendor-interface.h"

#if IS_ENABLED(CONFIG_DEV_RIL_BRIDGE)
#include <linux/dev_ril_bridge.h>
#endif
#if IS_ENABLED(CONFIG_LEDS_SM5714B)
#include <linux/leds-sm5714b.h>
#endif
#if IS_ENABLED(CONFIG_KG_DRV)
#include <linux/kg_drv.h>
#endif

#if IS_ENABLED(CONFIG_DEV_RIL_BRIDGE)
static int get_cp_adaptive_mipi(void)
{
	return IPC_SYSTEM_CP_ADAPTIVE_MIPI_INFO;
}
#endif

#if IS_ENABLED(CONFIG_KG_DRV)
static bool is_vendor_interface_kg_resource_is_locked(void)
{
	return kg_resource_is_locked(KG_RESOURCE_CAMERA);
}
#endif

static struct is_vendor_interface_ops ops = {
#if IS_ENABLED(CONFIG_SEC_ABC) //telos_bringup
	//.sec_abc_send_event = sec_abc_send_event,
#endif
#if IS_ENABLED(CONFIG_DEV_RIL_BRIDGE)
	.register_dev_ril_bridge_event_notifier = register_dev_ril_bridge_event_notifier,
	.get_cp_adaptive_mipi = get_cp_adaptive_mipi,
#endif
#if IS_ENABLED(CONFIG_LEDS_SM5714B)
	.sm5714b_fled_mode_ctrl = sm5714b_fled_mode_ctrl,
	.set_sm5714_rear_flash = set_sm5714_rear_flash,
	.get_sm5714_rear_flash = get_sm5714_rear_flash,
#endif
#if IS_ENABLED(CONFIG_KG_DRV)
	.kg_resource_is_locked = is_vendor_interface_kg_resource_is_locked,
#endif
};

static int __init is_vendor_interface_init(void)
{
	int ret = 0;
	is_vendor_register_ops(&ops);
	pr_info("%s\n", __func__);
	return ret;
}

static void is_vendor_interface_exit(void)
{
	pr_info("%s\n", __func__);
}

module_init(is_vendor_interface_init);
module_exit(is_vendor_interface_exit);
MODULE_DESCRIPTION("Vendor image subsystem interface");
MODULE_LICENSE("GPL");
