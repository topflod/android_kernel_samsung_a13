/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_TS_SYSFS_H_
#define _SEC_TS_SYSFS_H_

#include <linux/device.h>

#define SENSITIVITY_POINT_CNT	12 /* bar type 9, flex mode 12, watch 5 */

enum tsp_enabled_index {
	TSP_ON_EARLY = 1,
	TSP_ON_LATE,
	TSP_OFF_EARLY,
	TSP_OFF_LPM,
	TSP_SHUTDOWN,
};

enum tsp_sysfs_attr_index {
	TSP_SYSFS_HW_PARAM = 1,
	TSP_SYSFS_GET_LP_DUMP,
	TSP_SYSFS_SENSITIVITY,
	TSP_SYSFS_FOD_POS,
	TSP_SYSFS_FOD_INFO,
	TSP_SYSFS_AOD_ACTIVE_AREA,
	TSP_SYSFS_VIRTUAL_PROX,
	TSP_SYSFS_DEBUG_INFO,
	TSP_SYSFS_ENABLED_TDDI,
	TSP_SYSFS_MAX,
};

struct sec_input_sysfs_attr;
struct sec_ts_plat_data;
int sec_ts_sysfs_init(struct sec_ts_plat_data *pdata, struct sec_input_sysfs_attr *sysfs, int sysfs_len);
void sec_ts_sysfs_exit(struct sec_ts_plat_data *pdata);
#endif /* _SEC_TS_SYSFS_H_ */
