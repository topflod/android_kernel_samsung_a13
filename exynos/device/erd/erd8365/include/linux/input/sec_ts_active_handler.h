/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_TS_ACTIVE_HANDLER_H_
#define _SEC_TS_ACTIVE_HANDLER_H_

#include <linux/device.h>

struct sec_ts_plat_data;
void sec_ts_active_handler_init(int device_id, struct sec_ts_plat_data *pdata);
struct device *sec_ts_active_get_dev(void);

/* used internally */
void sec_ts_active_set_folding(int state);
void *sec_ts_active_get(void);
void *sec_ts_active_switch_device(void);

#endif /* _SEC_TS_ACTIVE_HANDLER_H_ */
