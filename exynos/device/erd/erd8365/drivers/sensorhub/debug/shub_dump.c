/*
 *  Copyright (C) 2018, Samsung Electronics Co. Ltd. All Rights Reserved.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 */

#include "../sensorhub/shub_device.h"
#include "../comm/shub_iio.h"
#include "../sensormanager/shub_sensor.h"
#include "../sensormanager/shub_sensor_type.h"
#include "../utility/shub_utility.h"
#include "../vendor/shub_vendor.h"
#include "shub_mini_dump.h"
#include "shub_dump.h"

#include <linux/version.h>
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>

#define SENSORHUB_DUMP_NOTI_EVENT 0xFC

char *sensorhub_dump;
int sensorhub_dump_size;
char *sensorhub_mini_dump;
int retry_cnt = 3;



#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 18, 0))
static ssize_t shub_mini_dump_read(struct file *file, struct kobject *kobj, const struct bin_attribute *battr, char *buf,
	loff_t off, size_t size)
#else
static ssize_t shub_mini_dump_read(struct file *file, struct kobject *kobj, struct bin_attribute *battr, char *buf,
	loff_t off, size_t size)
#endif
{
	memcpy_fromio(buf, battr->private + off, size);
	return size;
}
BIN_ATTR_RO(shub_mini_dump, 0);

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 18, 0))
static ssize_t shub_dump_read(struct file *file, struct kobject *kobj, const struct bin_attribute *battr, char *buf,
			      loff_t off, size_t size)
#else
static ssize_t shub_dump_read(struct file *file, struct kobject *kobj, struct bin_attribute *battr, char *buf,
			      loff_t off, size_t size)
#endif
{
	memcpy_fromio(buf, battr->private + off, size);
	return size;
}
BIN_ATTR_RO(shub_dump, 0);

struct bin_attribute *shub_dump_bin_attrs[] = {
	&bin_attr_shub_dump,
	&bin_attr_shub_mini_dump,
};

static int create_dump_bin_file(void)
{
	int ret;
	uint64_t i;
	struct shub_data_t *data = get_shub_data();

	shub_infof();

	do {
		sensorhub_dump = (char *)kvzalloc(sensorhub_dump_size, GFP_KERNEL);
		if (ZERO_OR_NULL_PTR(sensorhub_dump)) {
			shub_infof("fail to alloc dump memory");
			ret = -EINVAL;
			break;
		}

		sensorhub_mini_dump = (char *)kvzalloc(MINI_DUMP_LENGTH, GFP_KERNEL);
		if (ZERO_OR_NULL_PTR(sensorhub_mini_dump)) {
			shub_infof("fail to alloc mini dump memory");
			ret = -EINVAL;
			break;
		}

		shub_infof("dump size %d", sensorhub_dump_size);

		bin_attr_shub_dump.size = sensorhub_dump_size;
		bin_attr_shub_dump.private = sensorhub_dump;

		bin_attr_shub_mini_dump.size = MINI_DUMP_LENGTH;
		bin_attr_shub_mini_dump.private = sensorhub_mini_dump;

		for (i = 0; i < ARRAY_SIZE(shub_dump_bin_attrs); i++) {
			struct bin_attribute *battr = shub_dump_bin_attrs[i];

			ret = device_create_bin_file(data->sysfs_dev, battr);
			if (ret < 0) {
				shub_errf("Failed to create file: %s %d", battr->attr.name, ret);
				break;
			}
		}

		if (ret >= 0)
			break;

		kvfree_and_clear(sensorhub_dump);
		kvfree_and_clear(sensorhub_mini_dump);
		sensorhub_dump_size = 0;
		retry_cnt--;
	} while (retry_cnt > 0);

	return ret;
}

void write_shub_dump_file(char *dump, int dumpsize, int type, int count)
{
	char buffer[3];

	if (!dump) {
		shub_errf("dump is NULL");
		return;
	} else if (dumpsize != sensorhub_dump_size) {
		shub_errf("dump size is wrong %d(%d), retry_cnt(%d)", dumpsize, sensorhub_dump_size, 3-retry_cnt);
		return;
	} else if (ZERO_OR_NULL_PTR(sensorhub_dump)) {
		shub_errf("sensorhub_dump is NULL");
		return;
	}

	memcpy_fromio(sensorhub_dump, dump, sensorhub_dump_size);

	shub_infof("%d %d", type, count);

	buffer[0] = SENSORHUB_DUMP_NOTI_EVENT;
	buffer[1] = type;
	buffer[2] = count;
	shub_report_sensordata(SENSOR_TYPE_SENSORHUB, get_current_timestamp(), buffer, sizeof(buffer));
}

void write_shub_mini_dump_file(char *dump, int dumpsize, int type, int count) {
	char buffer[3];

	if (!dump) {
		shub_errf("mini dump is NULL");
		return;
	} else if (dumpsize > MINI_DUMP_LENGTH) {
		shub_errf("mini dump size is wrong %d", dumpsize);
		return;
	} else if (ZERO_OR_NULL_PTR(sensorhub_mini_dump)) {
		shub_errf("sensorhub_mini_dump is NULL");
		return;
	}

	memcpy_fromio(sensorhub_mini_dump, dump, dumpsize);

	shub_infof("%d %d", type, count);

	buffer[0] = SENSORHUB_DUMP_NOTI_EVENT;
	buffer[1] = type;
	buffer[2] = count;
	shub_report_sensordata(SENSOR_TYPE_SENSORHUB, get_current_timestamp(), buffer, sizeof(buffer));
}

void write_shub_last_buf_dump_file(char *dump, int dumpsize, int type, int count)
{
	char buffer[3];

	if (!dump) {
		shub_errf("last buf dump is NULL");
		return;
	} else if (dumpsize > sensorhub_dump_size) {
		shub_errf("last buf dump size is wrong %d(%d)", dumpsize, sensorhub_dump_size);
		return;
	} else if (ZERO_OR_NULL_PTR(sensorhub_dump)) {
		shub_errf("sensorhub_dump is NULL");
		return;
	}

	memset(sensorhub_dump, 0, sensorhub_dump_size);
	memcpy(sensorhub_dump, dump, dumpsize);

	shub_infof("%d %d", type, count);

	buffer[0] = SENSORHUB_DUMP_NOTI_EVENT;
	buffer[1] = type;
	buffer[2] = count;
	shub_report_sensordata(SENSOR_TYPE_SENSORHUB, get_current_timestamp(), buffer, sizeof(buffer));
}

void initialize_shub_dump(void)
{
	shub_infof();

	sensorhub_dump_size = sensorhub_get_dump_size();
	create_dump_bin_file();
}

void remove_shub_dump(void)
{
	uint64_t i;
	struct shub_data_t *data = get_shub_data();

	if (ZERO_OR_NULL_PTR(sensorhub_dump))
		return;

	if (ZERO_OR_NULL_PTR(sensorhub_mini_dump))
		return;

	kvfree_and_clear(sensorhub_dump);
	kvfree_and_clear(sensorhub_mini_dump);

	for (i = 0; i < ARRAY_SIZE(shub_dump_bin_attrs); i++)
		device_remove_bin_file(data->sysfs_dev, shub_dump_bin_attrs[i]);
}
