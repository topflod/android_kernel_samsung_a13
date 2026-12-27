/*
 *
 * Zinitix ZT touch driver
 *
 * Copyright (C) 2013 Samsung Electronics Co.Ltd
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 */

#ifndef _ZINITIX_TS_H
#define _ZINITIX_TS_H

enum {
	COORDINATE_EVENT = 0,
	STATUS_EVENT,
	GESTURE_EVENT,
	CUSTOM_EVENT,
} EVENT_ID;

enum {
	TOUCH_NOTYPE = -1,
	TOUCH_NORMAL,
	TOUCH_HOVER,
	TOUCH_FLIP_COVER,
	TOUCH_GLOVE,
	TOUCH_STYLUS,
	TOUCH_PALM,
	TOUCH_WET,
	TOUCH_PROXIMITY,
	TOUCH_JIG,
} TOUCH_TYPE;

enum {
	SWIPE_UP = 0,
	DOUBLE_TAP,
	PRESSURE,
	FINGERPRINT,
	SINGLE_TAP,
	GESTURE_NONE = 255,
} GESTURE_TYPE;

static bool init_touch(struct zt_ts_info *info);
static bool zt_ts_reinit(struct zt_ts_info *info);
static void zt_ts_print_rawdata(struct zt_ts_info *info, struct tsp_raw_data *raw_data, int type, int gap);
static bool zt_ts_power_control(struct zt_ts_info *info, bool ctl);

#if ESD_TIMER_INTERVAL
static void esd_timer_init(struct zt_ts_info *info);
static void esd_timeout_handler(struct timer_list *t);
static void esd_timer_stop(struct zt_ts_info *info);
static void esd_timer_start(u16 sec, struct zt_ts_info *info);
#endif

#ifdef TCLM_CONCEPT
int zt_ts_get_nvm_data(struct zt_ts_info *info, u8 addr, u8 *values, u16 length);
int zt_ts_set_nvm_data(struct zt_ts_info *info, u8 addr, u8 *values, u16 length);
int zt_tclm_data_read(struct device *dev, int address);
#endif

#endif /* _ZINITIX_TS_H */
