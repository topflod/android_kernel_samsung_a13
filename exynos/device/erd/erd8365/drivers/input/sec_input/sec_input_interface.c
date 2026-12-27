// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/module.h>
#include "sec_input_common.h"
#include "sec_input_sysfs.h"
#include "sec_ts.h"

int sec_input_interface_open(struct device *dev/*vendor device*/, int type,
				struct sec_cmd *cmds, int len,
				struct sec_input_sysfs_attr *sysfs, int sysfs_len,
							struct attribute_group *vendor_attrs)
{
	sec_input_platform_data *pdata;
	struct sec_cmd_data *cmd_data;
	const char *device_name;
	int devt;

	SEC_NULL_RETURN_ERR(dev);
	pdata = dev->platform_data;
	cmd_data = cmd_of_platform(pdata);

	SEC_NULL_RETURN_ERR(cmd_data);

	switch (type) {
	case SEC_CLASS_DEVT_TSP:
		device_name = SEC_CLASS_DEV_NAME_TSP;
		break;
	case SEC_CLASS_DEVT_TSP1:
		device_name = SEC_CLASS_DEV_NAME_TSP1;
		break;
	case SEC_CLASS_DEVT_TSP2:
		device_name = SEC_CLASS_DEV_NAME_TSP2;
		break;
	case SEC_CLASS_DEVT_TKEY:
		device_name = SEC_CLASS_DEV_NAME_TKEY;
		break;
	case SEC_CLASS_DEVT_WACOM:
		device_name = SEC_CLASS_DEV_NAME_WACOM;
		break;
	case SEC_CLASS_DEVT_SIDEKEY:
		device_name = SEC_CLASS_DEV_NAME_SIDEKEY;
		break;
	case SEC_CLASS_DEVT_TOUCHPAD:
		device_name = SEC_CLASS_DEV_NAME_TOUCHPAD;
		break;
	case SEC_CLASS_DEVT_KEYBOARD:
		device_name = SEC_CLASS_DEV_NAME_KEYBOARD;
		break;
	default:
		input_err(true, NULL, "%s: not defined type=%d\n", __func__, type);
		return -ENODEV;
	}

	pdata->sec_dev = sec_input_create_sec_class(pdata, device_name, type);
	if (IS_ERR(pdata->sec_dev)) {
		input_err(true, NULL, "%s: %s: failed to create device for the sysfs\n", device_name, __func__);
		return -ENODEV;
	}
	input_info(true, pdata->sec_dev, "%s: device created as devt %d\n", __func__, pdata->sec_dev->devt);

	dev_set_drvdata(pdata->sec_dev, pdata);
	if (IS_ERR_OR_NULL(pdata->dev))
		pdata->dev = dev;

	if (sec_cmd_init(pdata->sec_dev, cmd_data, cmds, len, device_name) < 0)
		goto err_cmd_init;

	if (sec_input_sysfs_init(pdata, type, sysfs, sysfs_len) < 0)
		goto err_sysfs_init;

	if (vendor_attrs)
		sec_input_sysfs_init_vendor(pdata, vendor_attrs);

	sec_cmd_io_init(cmd_data, type);

	input_info(true, pdata->sec_dev, "%s: done\n", __func__);
	pdata->probe_done = true;
	sec_input_send_probed_uevent(pdata->sec_dev);
	return 0;

err_sysfs_init:
	sec_cmd_exit(pdata->sec_dev, cmd_data);
err_cmd_init:
	dev_set_drvdata(pdata->sec_dev, NULL);
	devt = pdata->sec_dev->devt;
	pdata->sec_dev = NULL;
	sec_input_destroy_sec_class(devt);
	return -ENODEV;
}
EXPORT_SYMBOL(sec_input_interface_open);


void sec_input_interface_close(struct device *dev, int type)
{
	sec_input_platform_data *pdata;
	struct sec_cmd_data *cmd_data;
	int devt;

	SEC_NULL_RETURN(dev);
	pdata = dev->platform_data;
	cmd_data = cmd_of_platform(pdata);

	SEC_NULL_RETURN(cmd_data);

	if (pdata->sec_dev == NULL) {
		input_info(true, NULL, "%s: fac_dev is already NULL\n", __func__);
		return;
	}

	input_info(true, dev, "%s\n", __func__);

	sec_input_sysfs_exit(pdata, type);
	sec_cmd_exit(pdata->sec_dev, cmd_data);
	dev_set_drvdata(pdata->sec_dev, NULL);
	devt = pdata->sec_dev->devt;
	pdata->sec_dev = NULL;
	sec_input_destroy_sec_class(devt);
}
EXPORT_SYMBOL(sec_input_interface_close);
MODULE_DESCRIPTION("Samsung Input Device Interface");
MODULE_LICENSE("GPL");
