/*
 * Copyright (c) 2020 Samsung Electronics Co., Ltd All Rights Reserved
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#ifndef __SUBSYSTEM_H__
#define __SUBSYSTEM_H__

#include <linux/kconfig.h>
#include <linux/module.h>

#define tzdev_initcall(fn)
#define tzdev_exitcall(fn)
#define tzdev_early_initcall(fn)
#define tzdev_late_initcall(fn)

int tzdev_call_init_array(void);

#endif /* __SUBSYSTEM_H__ */