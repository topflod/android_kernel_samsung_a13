/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (C) 2025 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef	__SEC_HALL_DUMPKEY_H__
#define __SEC_HALL_DUMPKEY_H__
struct sec_hall_dumpkey_param {
	unsigned int keycode;
	int down;
};

struct hall_dump_callbacks {
	void (*inform_dump)(struct device *dev);
};
#endif /* __SEC_HALL_DUMPKEY_H__ */
