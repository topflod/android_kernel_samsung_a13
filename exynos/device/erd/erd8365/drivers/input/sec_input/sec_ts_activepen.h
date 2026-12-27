/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_TS_ACTIVEPEN_H_
#define _SEC_TS_ACTIVEPEN_H_

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/workqueue.h>
#include <linux/stat.h>
#include <linux/err.h>
#include <linux/sched.h>
#include <linux/input.h>
#include <linux/sysfs.h>

#include <linux/miscdevice.h>
#include <linux/mutex.h>

#define MAX_PEN_DATA_SIZE	2048

#define IOCTL_ACTIVE_PEN_READ		_IOR('P', 0, struct pen_data)

struct pen_data {
	int num;
	u8 data[MAX_PEN_DATA_SIZE];
};

struct sec_input_activepen_device {
	struct device *dev;
	struct device *fac_dev;
	struct mutex lock;
	int count;
	char data[16];
	int data_len;
	int (*ack)(struct device *dev, char *data, int len);
	int (*enable)(struct device *dev, int enable);
};

#if IS_ENABLED(CONFIG_SEC_INPUT_ACTIVEPEN)
void sec_input_activepen_copy_to_user(u8 *data, int len);
void sec_input_activepen_request_to_user(u8 *data, int len);
struct sec_input_activepen_device *sec_input_activepen_init(struct device *dev);
#else
static inline void sec_input_activepen_copy_to_user(u8 *data, int len) {}
static inline void sec_input_activepen_request_to_user(u8 *data, int len) {}
static inline struct sec_input_activepen_device *sec_input_activepen_init(struct device *dev) { return 0; }
#endif
#endif
