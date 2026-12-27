/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (C) 2025 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_INPUT_SYSFS_H_
#define _SEC_INPUT_SYSFS_H_

#include <linux/device.h>

#define SEC_SYSFS_MAX  30
#define SEC_INPUT_SYSFS(attr_name, attr_id, r_func, w_func) \
						.name = attr_name, .attr = attr_id, .show = r_func, .store = w_func

struct sec_input_sysfs_attr {
	const char *name;
	u8 attr;
	int	(*show)(struct device *dev, char *buf, size_t count);
	int (*store)(struct device *dev, const char *buf, size_t count, int value);
};

struct sec_sysfs_data {
	bool created;
	struct sec_input_sysfs_attr *common_attrs[SEC_SYSFS_MAX];
	struct attribute_group *vendor_attrs;
};

struct device *sec_input_create_sec_class(void *data, const char *name, int type);
void sec_input_destroy_sec_class(int devt);

struct sec_ts_plat_data;
int sec_input_sysfs_init(struct sec_ts_plat_data *pdata, int type, struct sec_input_sysfs_attr *sysfs, int sysfs_len);
int sec_input_sysfs_init_vendor(struct sec_ts_plat_data *pdata, struct attribute_group *vendor_attr_group);
void sec_input_sysfs_exit(struct sec_ts_plat_data *pdata, int type);

#endif /* _SEC_INPUT_SYSFS_H_ */
