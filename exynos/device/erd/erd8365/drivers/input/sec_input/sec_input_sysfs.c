// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/module.h>
#include "sec_input_sysfs.h"
#include "sec_input_common.h"
#include "sec_ts_sysfs.h"
#if IS_ENABLED(CONFIG_DRV_SAMSUNG)
#include <linux/sec_class.h>
#else
struct class *sec_input_class;
#endif

static ssize_t enabled_show(struct device *dev, struct device_attribute *attr,
					char *buf)
{
	sec_input_platform_data *pdata;
	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);
	pdata = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(pdata);

	if (!pdata->enable_sysinput_enabled)
		return -EINVAL;

	input_info(true, pdata->dev, "%s: enabled %d\n", __func__, atomic_read(&pdata->enabled));

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d", atomic_read(&pdata->enabled));
}

static void enabled_tddi(sec_input_platform_data *pdata, int onoff, int early)
{
	ktime_t start_time;
	int value = 0;
	struct sec_input_sysfs_attr *attr_vendor = pdata->sysfs_data.common_attrs[TSP_SYSFS_ENABLED_TDDI];

	if (IS_ERR_OR_NULL(attr_vendor) || IS_ERR_OR_NULL(attr_vendor->store)) {
		input_err(true, pdata->dev, "%s: vendor enabled is not registered.\n", __func__);
		return;
	}

	switch (onoff) {
	case DISPLAY_STATE_ON:
	case DISPLAY_STATE_DOZE:
	case DISPLAY_STATE_DOZE_SUSPEND:
		if (early == DISPLAY_EVENT_EARLY) {
			value = TSP_ON_EARLY;
		} else if (early == DISPLAY_EVENT_LATE) {
			start_time = ktime_get();
			attr_vendor->store(pdata->dev, NULL, 0, TSP_ON_LATE);
			pdata->enable_time = ktime_ms_delta(ktime_get(), start_time);
		}
		break;
	case DISPLAY_STATE_OFF:
		if (early == DISPLAY_EVENT_EARLY)
			value = TSP_OFF_EARLY;
		break;
	case DISPLAY_STATE_LPM_OFF:
		value = TSP_OFF_LPM;
		break;
	case DISPLAY_STATE_SERVICE_SHUTDOWN:
		value = TSP_SHUTDOWN;
		break;
	default:
		return;
	}

	if (value != 0)
		attr_vendor->store(pdata->dev, NULL, 0, value);
}
static ssize_t enabled_store(struct device *dev, struct device_attribute *attr,
			const char *buf, size_t count)
{
	int buff[2];
	int ret;
	ktime_t start_time;
	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);
	sec_input_platform_data *plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	if (!plat_data->enable_sysinput_enabled)
		return -EINVAL;

	ret = sscanf(buf, "%d,%d", &buff[0], &buff[1]);
	if (ret != 2) {
		input_err(true, plat_data->dev,
			 "%s: failed read params [%d]\n", __func__, ret);
		return -EINVAL;
	}

	if (plat_data->ic_info.tddi) {
		enabled_tddi(plat_data, buff[0], buff[1]);
		return count;
	}

	if (buff[0] == DISPLAY_STATE_ON && buff[1] == DISPLAY_EVENT_LATE) {
		input_info(true, plat_data->dev, "%s: DISPLAY_STATE_ON\n", __func__);
		if (atomic_read(&plat_data->enabled)) {
			input_err(true, plat_data->dev, "%s: device already enabled\n", __func__);
			goto out;
		}
		start_time = ktime_get();
		ret = sec_input_enable_device(plat_data);
		plat_data->enable_time = ktime_ms_delta(ktime_get(), start_time);
	} else if (buff[0] == DISPLAY_STATE_OFF && buff[1] == DISPLAY_EVENT_EARLY) {
		input_info(true, plat_data->dev, "%s: DISPLAY_STATE_OFF\n", __func__);
		if (!atomic_read(&plat_data->enabled)) {
			input_err(true, plat_data->dev, "%s: device already disabled\n", __func__);
			goto out;
		}
		ret = sec_input_disable_device(plat_data);
	} else if (buff[0] == DISPLAY_STATE_FORCE_ON) {
		input_info(true, plat_data->dev, "%s: DISPLAY_STATE_FORCE_ON\n", __func__);
		if (atomic_read(&plat_data->enabled)) {
			input_err(true, plat_data->dev, "%s: device already enabled\n", __func__);
			goto out;
		}
		ret = sec_input_enable_device(plat_data);
	} else if (buff[0] == DISPLAY_STATE_FORCE_OFF || buff[0] == DISPLAY_STATE_LPM_OFF) {
		input_info(true, plat_data->dev, "%s: %s\n", __func__, buff[0] == DISPLAY_STATE_FORCE_OFF ?
				"DISPLAY_STATE_FORCE_OFF" : "DISPLAY_STATE_LPM_OFF");
		if (!atomic_read(&plat_data->enabled)) {
			input_err(true, plat_data->dev, "%s: device already disabled\n", __func__);
			goto out;
		}
		ret = sec_input_disable_device(plat_data);
	}

	if (ret < 0)
		return ret;

out:
	return count;
}
static DEVICE_ATTR_RW(enabled);

struct device *sec_input_create_sec_class(void *data, const char *name, int type)
{
	SEC_NULL_RETURN_NULL(data);
	SEC_NULL_RETURN_NULL(name);

#if IS_ENABLED(CONFIG_DRV_SAMSUNG)
	return sec_device_create(data, name);

#else

	if (sec_input_class == NULL) {
#if (KERNEL_VERSION(6, 4, 0) <= LINUX_VERSION_CODE)
		sec_input_class = class_create(name);
#else
		sec_input_class = class_create(THIS_MODULE, name);
#endif
		if (IS_ERR(sec_input_class)) {
			input_err(true, NULL, "%s: %s: Failed to create class(sec) %ld\n",
				name, __func__, PTR_ERR(sec_input_class));
			return NULL;
		}
	}
	return device_create(sec_input_class, NULL, type, data, "%s", name);

#endif
}
EXPORT_SYMBOL(sec_input_create_sec_class);

void sec_input_destroy_sec_class(int devt)
{
#if IS_ENABLED(CONFIG_DRV_SAMSUNG)
	input_info(true, NULL, "%s: destroy devt %d\n", __func__, devt);
	sec_device_destroy(devt);
#else
	SEC_NULL_RETURN(sec_input_class);
	device_destroy(sec_input_class, devt);
#endif
}
EXPORT_SYMBOL(sec_input_destroy_sec_class);

int sec_input_sysfs_init(sec_input_platform_data *pdata, int type, struct sec_input_sysfs_attr *sysfs, int sysfs_len)
{
	struct device *dev;
	int ret;

	SEC_NULL_RETURN_ERR(pdata);
	dev = pdata->sec_dev;

	if (type == SEC_CLASS_DEVT_TSP ||
		type == SEC_CLASS_DEVT_TSP1 || type == SEC_CLASS_DEVT_TSP2) {
		if (sec_ts_sysfs_init(pdata, sysfs, sysfs_len) < 0) {
			input_err(true, dev, "%s: Failed to sec_ts_sysfs_init()\n", __func__);
			return SEC_ERROR;
		}
	}

	ret = sysfs_create_file(&dev->kobj, &dev_attr_enabled.attr);
	if (ret) {
		input_err(true, dev, "%s Failed(%d) to create sec dev_attr_enabled\n", __func__, ret);
		goto err_create_enabled;
	}

	if (!pdata->input_dev || sysfs_create_link(&dev->kobj, &pdata->input_dev->dev.kobj, "input") < 0) {
		input_err(true, dev,
				"%s: Failed to create input symbolic link\n",
				__func__);
		goto err_create_link;
	}

	return 0;

err_create_link:
    sysfs_remove_file(&dev->kobj, &dev_attr_enabled.attr);
err_create_enabled:
	if (type == SEC_CLASS_DEVT_TSP ||
		type == SEC_CLASS_DEVT_TSP1 || type == SEC_CLASS_DEVT_TSP2) {
		sec_ts_sysfs_exit(pdata);
	}

	return SEC_ERROR;
}

void sec_input_sysfs_exit(sec_input_platform_data *pdata, int type)
{
	struct device *dev;

	SEC_NULL_RETURN(pdata);
	dev = pdata->sec_dev;
	SEC_NULL_RETURN(dev);
	sysfs_remove_link(&dev->kobj, "input");

	if (pdata->sysfs_data.vendor_attrs)
		sysfs_remove_group(&dev->kobj, pdata->sysfs_data.vendor_attrs);
	pdata->sysfs_data.vendor_attrs = NULL;

	if (type == SEC_CLASS_DEVT_TSP ||
		type == SEC_CLASS_DEVT_TSP1 || type == SEC_CLASS_DEVT_TSP2)
		sec_ts_sysfs_exit(pdata);
}

int sec_input_sysfs_init_vendor(sec_input_platform_data *pdata, struct attribute_group *vendor_attr_group)
{
	struct device *dev;

	SEC_NULL_RETURN_ERR(pdata);
	SEC_NULL_RETURN_ERR(vendor_attr_group);
	int ret;

	dev = pdata->sec_dev;

	if (pdata->sysfs_data.vendor_attrs) {
		input_info(true, dev, "%s: vendor_attr_group. already created.\n", __func__);
		return 0;
	}

	ret = sysfs_create_group(&dev->kobj, vendor_attr_group);
	if (ret < 0) {
		input_err(true, dev, "%s: failed to create vendor_attr_group(%d)\n", __func__, ret);
		return SEC_ERROR;
	}
	pdata->sysfs_data.vendor_attrs = vendor_attr_group;
	input_info(true, dev, "%s: create vendor_attr_group: done\n", __func__);

	return 0;
}

MODULE_DESCRIPTION("Samsung input sysfs management");
MODULE_LICENSE("GPL");
