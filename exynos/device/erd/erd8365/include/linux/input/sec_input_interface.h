/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_INPUT_INTERFACE_H_
#define _SEC_INPUT_INTERFACE_H_

#include <linux/device.h>

struct sec_cmd;
struct sec_input_sysfs_attr;
int sec_input_interface_open(struct device *dev/*vendor device*/, int type,
				struct sec_cmd *cmds, int cmds_len,
				struct sec_input_sysfs_attr *sysfs, int sysfs_len,
				struct attribute_group *vendor_attrs);
void sec_input_interface_close(struct device *dev/*vendor device*/, int type);

#endif /* _SEC_INPUT_INTERFACE_H_ */
