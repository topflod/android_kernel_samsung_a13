// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _ZINITIX_SYSFS_H_
#define _ZINITIX_SYSFS_H_

#include <linux/device.h>

#include <linux/input/sec_input_sysfs.h>
#include <linux/input/sec_ts_sysfs.h>

extern struct zt_ts_info *misc_info;

int zt_hw_param_show(struct device *dev, char *buf, size_t count);
int zt_get_lp_dump(struct device *dev, char *buf, size_t count);
int zt_sensitivity_mode_show(struct device *dev, char *buf, size_t count);
int zt_sensitivity_mode_store(struct device *dev, const char *buf, size_t count, int value);
int zt_fod_pos_show(struct device *dev, char *buf, size_t count);
int zt_virtual_prox_show(struct device *dev, char *buf, size_t count);
int zt_virtual_prox_store(struct device *dev, const char *buf, size_t count, int value);
struct attribute_group *zt_get_attr_group(void);
#endif //_ZINITIX_SYSFS_H_
