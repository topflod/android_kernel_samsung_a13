// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "sec_input_common.h"
#include "sec_ts_activepen.h"

#if IS_ENABLED(CONFIG_DRV_SAMSUNG)
#include <linux/sec_class.h>
#endif

static struct sec_input_activepen_device *activepen_device;
static struct pen_data activepen_data;

void sec_input_activepen_send_uevent(char *data)
{
	char *event[3];
	char timestamp[32];
	char str_data[256];
	ktime_t calltime;
	u64 realtime;
	int curr_time;

	if (!activepen_device)
		return;

	calltime = ktime_get();
	realtime = ktime_to_ns(calltime);
	do_div(realtime, NSEC_PER_USEC);
	curr_time = realtime / USEC_PER_MSEC;
	snprintf(timestamp, 32, "TIMESTAMP=%d", curr_time);

	memcpy(str_data, data, sizeof(str_data));

	input_info(true, activepen_device->fac_dev, "%s: time:%s, data:%s\n",
			__func__, timestamp, str_data);

	event[0] = timestamp;
	event[1] = str_data;
	event[2] = NULL;

	kobject_uevent_env(&activepen_device->fac_dev->kobj, KOBJ_CHANGE, event);
}

void sec_input_activepen_request_to_user(u8 *data, int len)
{
	char temp[8] = { 0 };
	char buffer[256] = { 0 };
	int ii;

	if (!activepen_device)
		return;

	if (len > 16) {
		input_err(true, activepen_device->fac_dev, "%s: invalid length: %d\n", __func__, len);
		return;
	}
/*
	activepen_device->data_len = len;
	input_info(true, activepen_device->fac_dev, "%s: %02X, %02X, %02X, %02X, %02X, %02X, %02X\n",
		__func__, data[0], data[1], data[2], data[3], data[4], data[5], data[6]);
*/
	snprintf(buffer, sizeof(buffer), "DATA=");
	for (ii = 0; ii < len; ii++) {
		if (ii == (len - 1))
			snprintf(temp, sizeof(temp), "%02X", data[ii]);
		else
			snprintf(temp, sizeof(temp), "%02X,", data[ii]);

		strlcat(buffer, temp, sizeof(buffer));
	}
	sec_input_activepen_send_uevent(buffer);
}
EXPORT_SYMBOL(sec_input_activepen_request_to_user);

void sec_input_activepen_copy_to_user(u8 *data, int len)
{
	char *buffer;

	if (!activepen_device)
		return;

	buffer = activepen_data.data;

	if (len > MAX_PEN_DATA_SIZE) {
		input_err(true, activepen_device->fac_dev, "%s: over than allocated length, %d\n", __func__, len);
		return;
	}

	activepen_data.num = len;

	mutex_lock(&activepen_device->lock);

	memcpy(buffer, data, len);

	input_info(true, activepen_device->fac_dev, "%s: %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X\n",
				__func__, buffer[0], buffer[1], buffer[2], buffer[3],
				buffer[4], buffer[5], buffer[6], buffer[7]);

	mutex_unlock(&activepen_device->lock);
	snprintf(activepen_device->data, sizeof(activepen_device->data), "rawdata");
	sysfs_notify(&activepen_device->fac_dev->kobj, NULL, "activepen");
}
EXPORT_SYMBOL(sec_input_activepen_copy_to_user);

static long sec_input_activepen_ioctl(struct file *file, unsigned int cmd,  void __user *p, int compat_mode)
{
	if (!activepen_device)
		return -ENODEV;

	mutex_lock(&activepen_device->lock);

	if (cmd == IOCTL_ACTIVE_PEN_READ) {
		if (copy_to_user(p, (void *)&activepen_data, sizeof(struct pen_data))) {
			input_err(true, activepen_device->fac_dev, "%s: failed to copyt_to_user\n", __func__);
			mutex_unlock(&activepen_device->lock);
			return -EFAULT;
		}
	}
	if (activepen_device->count > 0x7fffffff)
		activepen_device->count = 0;
	else
		activepen_device->count = 1;

	mutex_unlock(&activepen_device->lock);
	return 0;
}

static long sec_input_activepen_unlocked_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	return sec_input_activepen_ioctl(file, cmd, (void __user *)arg, 0);
}

static long sec_input_activepen_compat_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	return sec_input_activepen_ioctl(file, cmd, (void __user *)arg, 1);
}

static int sec_input_activepen_ioctl_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int sec_input_activepen_ioctl_close(struct inode *inode, struct file *file)
{
	return 0;
}

static const struct file_operations misc_activepen_fos = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = sec_input_activepen_unlocked_ioctl,
	.compat_ioctl = sec_input_activepen_compat_ioctl,
	.open = sec_input_activepen_ioctl_open,
	.release = sec_input_activepen_ioctl_close,
};

static struct miscdevice misc_activepen = {
	.fops = &misc_activepen_fos,
	.minor = MISC_DYNAMIC_MINOR,
	.name = "activepen",
};

static ssize_t activepen_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	if (!activepen_device)
		return -ENODEV;
	return snprintf(buf, MAX_PEN_DATA_SIZE, "%s", activepen_device->data);
}

static ssize_t activepen_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
	if (!activepen_device)
		return -ENODEV;
	input_info(true, activepen_device->fac_dev, "%s: buf: %s\n", __func__, buf);

	return count;
}

static ssize_t request_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	if (!activepen_device)
		return -ENODEV;
	return snprintf(buf, MAX_PEN_DATA_SIZE, "%s", activepen_device->data);
}

static ssize_t request_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
	int data = 0;
	int ret;

	if (!activepen_device)
		return -ENODEV;

	ret = 0;
	if (strncmp(buf, "connected", 9) == 0) {
		if (activepen_device->enable) {
			ret = activepen_device->enable(activepen_device->dev, 1);
			input_info(true, activepen_device->fac_dev, "%s: buf: %s, ret: %d\n", __func__, buf, ret);
		}
	} else if (strncmp(buf, "disconnected", 12) == 0) {
		if (activepen_device->enable) {
			ret = activepen_device->enable(activepen_device->dev, 0);
			input_info(true, activepen_device->fac_dev, "%s: buf: %s, ret: %d\n", __func__, buf, ret);
		}
	} else {
		ret = kstrtoint(buf, 10, &data);
		input_info(true, activepen_device->fac_dev, "%s: buf: %s, %d ret:%d\n", __func__, buf, data, ret);
		if (data == 1) {
			u8 ack_data[3] = { 1, 0, 0 };//will be set by user

			if (activepen_device->ack)
				activepen_device->ack(activepen_device->dev, ack_data, sizeof(ack_data));
		}
	}

	return count;
}

static DEVICE_ATTR_RW(activepen);
static DEVICE_ATTR_RW(request);

static struct attribute *activepen_attrs[] = {
	&dev_attr_activepen.attr,
	&dev_attr_request.attr,
	NULL,
};

static struct attribute_group activepen_attr_group = {
	.attrs = activepen_attrs,
};

struct sec_input_activepen_device *sec_input_activepen_init(struct device *dev)
{
	int ret;

	input_info(true, dev, "%s: sizeof(struct pen_data): %d\n", __func__, (int)sizeof(struct pen_data));

	activepen_device = devm_kzalloc(dev, sizeof(struct sec_input_activepen_device), GFP_KERNEL);
	if (!activepen_device)
		return NULL;

	activepen_device->dev = dev;
#if IS_ENABLED(CONFIG_DRV_SAMSUNG)
	activepen_device->fac_dev = sec_device_create(dev, "activepen");
	ret = sysfs_create_group(&activepen_device->fac_dev->kobj, &activepen_attr_group);
	if (ret < 0)
		return NULL;

	input_info(true, activepen_device->fac_dev, "%s: sysfs_create_group: ret: %d\n", __func__, ret);
#endif
	activepen_device->count = 1;

	mutex_init(&activepen_device->lock);

	ret = misc_register(&misc_activepen);
	if (ret < 0)
		return NULL;

	input_info(true, activepen_device->fac_dev, "%s: misc_register: ret: %d\n", __func__, ret);
	return activepen_device;
}
EXPORT_SYMBOL(sec_input_activepen_init);

MODULE_DESCRIPTION("Samsung input activepen");
MODULE_LICENSE("GPL");
