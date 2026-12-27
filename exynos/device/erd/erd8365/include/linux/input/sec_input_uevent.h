/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (C) 2025 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_INPUT_UEVENT_H_
#define _SEC_INPUT_UEVENT_H_

#include <linux/device.h>

typedef enum sec_input_status_uevent_type {
	STATUS_TYPE_WET = 0,
	STATUS_TYPE_NOISE,
	STATUS_TYPE_FREQ,
	STATUS_TYPE_WIRELESS,
} SEC_INPUT_UEVENT_STATUS;

typedef enum sec_input_taas_uevent_type {
	TAAS_STM_FORCE_CAL = 1,
	TAAS_MAX,
} SEC_INPUT_UEVENT_TAAS;

void sec_input_send_uevent(struct device *sec_dev, char *test, char *result);
void sec_input_send_probed_uevent(struct device *sec_dev);

struct sec_ts_plat_data;
void sec_input_send_status_uevent(struct sec_ts_plat_data *pdata, SEC_INPUT_UEVENT_STATUS type, int value);
void sec_input_send_taas_uevent(struct sec_ts_plat_data *pdata, SEC_INPUT_UEVENT_TAAS type);
void sec_input_send_gesture_uevent(struct sec_ts_plat_data *pdata, int type, int x, int y);
void sec_input_send_cover_uevent(struct sec_ts_plat_data *pdata, int status);
void sec_input_result_pass_uevent(struct sec_ts_plat_data *pdata, char *test);
void sec_input_result_fail_uevent(struct sec_ts_plat_data *pdata, char *test);
void sec_input_result_reset_uevent(struct sec_ts_plat_data *pdata, char *test);
void sec_input_result_i2c_uevent(struct sec_ts_plat_data *pdata, char *test);
#endif /* _SEC_INPUT_UEVENT_H_ */
