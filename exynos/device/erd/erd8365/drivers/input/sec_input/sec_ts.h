/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_ts.h
 *
 * Touchscreen specific definitions for Samsung input device driver
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_TS_H_
#define _SEC_TS_H_

#include <linux/device.h>
#include <linux/input.h>

#include "sec_tclm_v2.h"
#include "sec_ts_fold_handler.h"
#include "sec_input_platform_data.h"
#include "sec_input_cmd.h"
#include "sec_input_sysfs.h"
#if IS_ENABLED(CONFIG_TOUCHSCREEN_DUMP_MODE)
#include "sec_input_dumpkey.h"
#endif

enum wireless_charger_param {
	TYPE_WIRELESS_CHARGER_NONE	= 0,
	TYPE_WIRELESS_CHARGER		= 1,
	TYPE_WIRELESS_BATTERY_PACK	= 3,
};


void sec_ts_print_info(sec_input_platform_data *pdata, struct sec_tclm_data *tdata);
bool sec_ts_need_ic_off(struct sec_ts_plat_data *pdata);
bool sec_ts_is_secure_mode(struct sec_ts_plat_data *pdata);
bool sec_ts_need_fw_update(struct sec_ts_plat_data *pdata);

void sec_ts_coord_event_sync_slot(sec_input_platform_data *pdata);
void sec_ts_proximity_report(sec_input_platform_data *pdata, int data);
void sec_ts_release_all_finger(sec_input_platform_data *pdata);
void sec_ts_coord_event_fill_slot(sec_input_platform_data *pdata, int t_id);
void sec_ts_store_status_event(sec_input_platform_data *pdata, u8 *event_buff);
void sec_ts_double_tap_event(sec_input_platform_data *pdata);

void sec_ts_set_grip_type(sec_input_platform_data *pdata, u8 set_type);
int sec_ts_store_grip_data(sec_input_platform_data *pdata, int *cmd_param);
void sec_ts_set_fod_info(sec_input_platform_data *pdata, int vi_x, int vi_y, int vi_size, int vi_event);
ssize_t sec_ts_get_fod_info(sec_input_platform_data *pdata, char *buf);
bool sec_ts_set_fod_rect(sec_input_platform_data *pdata, int *rect_data);
enum sec_input_error sec_ts_check_wirelesscharger(sec_input_platform_data *pdata, enum wireless_charger_param mode, int force);
void sec_ts_check_irq_fault(sec_input_platform_data *pdata);
enum sec_input_error sec_ts_set_temperature(sec_input_platform_data *pdata, int state);
int sec_ts_get_battery_temperature(sec_input_platform_data *pdata, u8 *temperature);

#endif /* _SEC_TS_H_ */
