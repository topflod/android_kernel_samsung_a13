// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "sec_input_common.h"
#include "sec_ts.h"

static int input_device_init(struct device *dev, enum input_device_type type, void *data);
static void set_prop(struct device *dev, struct input_dev *input_dev, enum input_device_type type, void *data);
static void set_prop_ts(struct device *dev, struct input_dev *input_dev, u8 propbit, void *data);
static void set_prop_proximity(struct device *dev, struct input_dev *input_dev, void *data);
static void set_prop_wacom(struct device *dev, struct input_dev *input_dev, void *data);
static void coord_log_press(struct sec_ts_plat_data *pdata, u8 t_id, const char *action);
static void coord_log_release(struct sec_ts_plat_data *pdata, u8 t_id, const char *action);
static void coord_log(sec_input_platform_data *pdata, u8 t_id, int action);
static void coord_report(sec_input_platform_data *pdata, u8 t_id);
static void location_detect(struct sec_ts_plat_data *pdata, int t_id);

int sec_input_device_register(struct device *dev, void *data, int type)
{
	int ret = 0;
	enum input_device_type start = type;
	enum input_device_type end = type;

	if (type == INPUT_DEVICE_TYPE_TOUCH) {
		start = INPUT_DEVICE_TYPE_TOUCH;
		end = INPUT_DEVICE_TYPE_PROXIMITY;
	}

	/* register input_dev */
	while (start <= end && start < INPUT_DEVICE_TYPE_MAX) {
		ret = input_device_init(dev, start, data);
		if (ret) {
			input_err(true, dev, "%s: Unable to register Input_Device_type:%d\n",
					__func__, start);
			return ret;
		}
		start++;
	}

	return 0;
}
EXPORT_SYMBOL(sec_input_device_register);


static int input_device_init(struct device *dev, enum input_device_type type, void *data)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;
	struct input_dev *input_dev = NULL;

	switch (type) {
	case INPUT_DEVICE_TYPE_TOUCH:
		input_dev = devm_input_allocate_device(dev);
		if (!input_dev) {
			input_err(true, dev, "%s: allocate input_dev err!\n", __func__);
			return -ENOMEM;
		}

		if (GET_FOLD_ID(pdata->fold) == FOLD_ID_SUB)
			input_dev->name = "sec_touchscreen2";
		else
			input_dev->name = "sec_touchscreen";
		pdata->input_dev = input_dev;
		break;
	case INPUT_DEVICE_TYPE_DEX_TOUCHPAD:
		if (pdata->support_dex) {
			input_dev = devm_input_allocate_device(dev);
			if (!input_dev) {
				input_err(true, dev, "%s: allocate input_dev err!\n", __func__);
				return -ENOMEM;
			}

			input_dev->name = "sec_touchpad";
			pdata->input_dev_pad = input_dev;
		} else {
			input_err(true, dev, "%s: Don't support dex!\n", __func__);
			return SEC_SUCCESS;
		}
		break;
	case INPUT_DEVICE_TYPE_PROXIMITY:
		if (pdata->support_ear_detect || pdata->support_lightsensor_detect) {
			input_dev = devm_input_allocate_device(dev);
			if (!input_dev) {
				input_err(true, dev, "%s: allocate input_dev err!\n", __func__);
				return -ENOMEM;
			}

			if (GET_FOLD_ID(pdata->fold) == FOLD_ID_SUB)
				input_dev->name = "sec_touchproximity2";
			else
				input_dev->name = "sec_touchproximity";
			pdata->input_dev_proximity = input_dev;
		} else {
			input_err(true, dev, "%s: Don't support ear_detect and support lightsensor_detect!\n", __func__);
			return SEC_SUCCESS;
		}
		break;
	case INPUT_DEVICE_TYPE_WACOM:
		input_dev = devm_input_allocate_device(dev);
		if (!input_dev) {
			input_err(true, dev, "%s: allocate input_dev err!\n", __func__);
			return -ENOMEM;
		}
		input_dev->name = "sec_e-pen";
		input_dev->hint_events_per_packet = 256;//hint 256 -> 2048 buffer size;
		if (input_dev->hint_events_per_packet < pdata->dev_extra_event_buffer)
			input_dev->hint_events_per_packet = pdata->dev_extra_event_buffer;
		pdata->input_dev = input_dev;
		set_prop_wacom(dev, input_dev, data);
		return input_register_device(input_dev);
	default:
		input_err(true, dev, "%s: Don't apply input_device_type! %d\n", __func__, type);
		return SEC_ERROR;
	}

	set_prop(dev, input_dev, type, data);
	return input_register_device(input_dev);
}

static void set_prop_wacom(struct device *dev, struct input_dev *input_dev, void *data)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;

	input_dev->phys = input_dev->name;
	input_dev->id.bustype = BUS_I2C;
	input_dev->dev.parent = dev;

	input_set_abs_params(input_dev, ABS_PRESSURE, 0, pdata->max_pressure, 0, 0);
	input_set_abs_params(input_dev, ABS_DISTANCE, 0, pdata->max_height, 0, 0);
	input_set_abs_params(input_dev, ABS_TILT_X, -pdata->max_x_tilt, pdata->max_x_tilt, 0, 0);
	input_set_abs_params(input_dev, ABS_TILT_Y, -pdata->max_y_tilt, pdata->max_y_tilt, 0, 0);

	input_set_abs_params(input_dev, ABS_X, 0, pdata->max_x, 4, 0);
	input_set_abs_params(input_dev, ABS_Y, 0, pdata->max_y, 4, 0);

	input_set_capability(input_dev, EV_KEY, BTN_TOOL_PEN);
	input_set_capability(input_dev, EV_KEY, BTN_TOOL_RUBBER);
	input_set_capability(input_dev, EV_KEY, BTN_TOUCH);
	input_set_capability(input_dev, EV_KEY, BTN_STYLUS);

	input_set_capability(input_dev, EV_SW, SW_PEN_INSERT);
	if (pdata->support_dual_garage)
		input_set_capability(input_dev, EV_SW, SW_PEN_REVERSE_INSERT);

	/* AOP */
	input_set_capability(input_dev, EV_KEY, KEY_WAKEUP_UNLOCK);
	input_set_capability(input_dev, EV_KEY, KEY_HOMEPAGE);

	/* flip cover */
	input_set_capability(input_dev, EV_SW, SW_FLIP);

	input_set_drvdata(input_dev, data);
}

static void set_prop(struct device *dev, struct input_dev *input_dev, enum input_device_type type, void *data)
{
	if (type == INPUT_DEVICE_TYPE_TOUCH)
		set_prop_ts(dev, input_dev, INPUT_PROP_DIRECT, data);
	else if (type == INPUT_DEVICE_TYPE_DEX_TOUCHPAD)
		set_prop_ts(dev, input_dev, INPUT_PROP_POINTER, data);
	else if (type == INPUT_DEVICE_TYPE_PROXIMITY)
		set_prop_proximity(dev, input_dev, data);
	else
		input_err(true, dev, "%s: Don't apply input_device_type! %d\n", __func__, type);
}

static void set_prop_ts(struct device *dev, struct input_dev *input_dev, u8 propbit, void *data)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;

	input_dev->phys = input_dev->name;
	input_dev->id.bustype = BUS_I2C;
	input_dev->dev.parent = dev;

	set_bit(EV_SYN, input_dev->evbit);
	set_bit(EV_KEY, input_dev->evbit);
	set_bit(EV_ABS, input_dev->evbit);
	set_bit(EV_SW, input_dev->evbit);
	set_bit(BTN_TOUCH, input_dev->keybit);
	set_bit(BTN_TOOL_FINGER, input_dev->keybit);
	set_bit(BTN_PALM, input_dev->keybit);
	set_bit(BTN_LARGE_PALM, input_dev->keybit);
	set_bit(KEY_INT_CANCEL, input_dev->keybit);

	set_bit(propbit, input_dev->propbit);
	set_bit(KEY_WAKEUP, input_dev->keybit);
	set_bit(KEY_WATCH, input_dev->keybit);
	set_bit(KEY_SLEEP, input_dev->keybit);

	input_set_abs_params(input_dev, ABS_MT_POSITION_X, 0, pdata->ic_info.max_x, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_POSITION_Y, 0, pdata->ic_info.max_y, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_TOUCH_MAJOR, 0, 255, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_TOUCH_MINOR, 0, 255, 0, 0);

	if (propbit == INPUT_PROP_POINTER)
		input_mt_init_slots(input_dev, SEC_TS_SUPPORT_TOUCH_COUNT, INPUT_MT_POINTER);
	else
		input_mt_init_slots(input_dev, SEC_TS_SUPPORT_TOUCH_COUNT, INPUT_MT_DIRECT);

	input_set_drvdata(input_dev, data);
}

static void set_prop_proximity(struct device *dev, struct input_dev *input_dev, void *data)
{
	input_dev->phys = input_dev->name;
	input_dev->id.bustype = BUS_I2C;
	input_dev->dev.parent = dev;

	set_bit(EV_SYN, input_dev->evbit);
	set_bit(EV_SW, input_dev->evbit);

	set_bit(INPUT_PROP_DIRECT, input_dev->propbit);

	input_set_abs_params(input_dev, ABS_MT_CUSTOM, 0, 0xFFFFFFFF, 0, 0);
	input_set_drvdata(input_dev, data);
}

void sec_ts_coord_event_sync_slot(sec_input_platform_data *pdata)
{
	if (pdata->fill_slot)
		input_sync(pdata->input_dev);
	pdata->fill_slot = false;
}
EXPORT_SYMBOL(sec_ts_coord_event_sync_slot);

void sec_ts_proximity_report(sec_input_platform_data *pdata, int data)
{
	if (!pdata->input_dev_proximity)
		return;

	if (pdata->support_lightsensor_detect) {
		if (data == PROX_EVENT_TYPE_LIGHTSENSOR_PRESS || data == PROX_EVENT_TYPE_LIGHTSENSOR_RELEASE) {
			input_report_abs(pdata->input_dev_proximity, ABS_MT_CUSTOM, data);
			input_sync(pdata->input_dev_proximity);
			input_info(true, pdata->dev, "%s: LIGHTSENSOR(%d)\n", __func__, data & 1);
			return;
		}
	}

	if (pdata->support_ear_detect) {
		if (!(pdata->mode.type.ear_detect || pdata->mode.on.pocket))
			return;

		input_report_abs(pdata->input_dev_proximity, ABS_MT_CUSTOM, data);
		input_sync(pdata->input_dev_proximity);
		input_info(true, pdata->dev, "%s: PROX(%d)\n", __func__, data);
	}
}
EXPORT_SYMBOL(sec_ts_proximity_report);

void sec_ts_release_all_finger(sec_input_platform_data *pdata)
{
	int i;

	if (!pdata->input_dev)
		return;

	if (pdata->touch_count > 0) {
		input_report_key(pdata->input_dev, KEY_INT_CANCEL, 1);
		input_sync(pdata->input_dev);
		input_report_key(pdata->input_dev, KEY_INT_CANCEL, 0);
		input_sync(pdata->input_dev);
	}

	if (pdata->input_dev_proximity) {
		input_report_abs(pdata->input_dev_proximity, ABS_MT_CUSTOM, 0xff);
		input_sync(pdata->input_dev_proximity);
	}

	for (i = 0; i < SEC_TS_SUPPORT_TOUCH_COUNT; i++) {
		input_mt_slot(pdata->input_dev, i);
		input_mt_report_slot_state(pdata->input_dev, MT_TOOL_FINGER, false);

		if (pdata->coord[i].action == SEC_TS_COORDINATE_ACTION_PRESS
				|| pdata->coord[i].action == SEC_TS_COORDINATE_ACTION_MOVE)
			coord_log(pdata, i, SEC_TS_COORDINATE_ACTION_FORCE_RELEASE);

		memset(&pdata->coord[i], 0, sizeof(struct sec_ts_coordinate));
		memset(&pdata->peak_coord[i], 0, sizeof(struct sec_ts_coordinate));
	}

	input_mt_slot(pdata->input_dev, 0);

	input_report_key(pdata->input_dev, BTN_PALM, false);
	input_report_key(pdata->input_dev, BTN_LARGE_PALM, false);
	input_report_key(pdata->input_dev, BTN_TOUCH, false);
	input_report_key(pdata->input_dev, BTN_TOOL_FINGER, false);
	pdata->palm_flag = 0;
	pdata->touch_count = 0;
	pdata->hw_param.check_multi = 0;

	input_sync(pdata->input_dev);
}
EXPORT_SYMBOL(sec_ts_release_all_finger);

void sec_ts_coord_event_fill_slot(sec_input_platform_data *pdata, int t_id)
{
	u8 saved_ttype = 0;

	if (pdata->coord[t_id].action == SEC_TS_COORDINATE_ACTION_RELEASE) {
		if (pdata->prev_coord[t_id].action == SEC_TS_COORDINATE_ACTION_NONE
				|| pdata->prev_coord[t_id].action == SEC_TS_COORDINATE_ACTION_RELEASE) {
			input_err(true, pdata->dev,
					"%s: tID %d released without press\n", __func__, t_id);
			return;
		}

		coord_report(pdata, t_id);
		if ((pdata->touch_count == 0) && !IS_ERR_OR_NULL(&pdata->interrupt_notify_work.work)) {
			if (pdata->interrupt_notify_work.work.func && list_empty(&pdata->interrupt_notify_work.work.entry))
				schedule_work(&pdata->interrupt_notify_work.work);
		}
		coord_log(pdata, t_id, SEC_TS_COORDINATE_ACTION_RELEASE);

		saved_ttype = pdata->coord[t_id].ttype;
		memset(&pdata->coord[t_id], 0, sizeof(struct sec_ts_coordinate));
		memset(&pdata->peak_coord[t_id], 0, sizeof(struct sec_ts_coordinate));
		pdata->coord[t_id].ttype = saved_ttype;

	} else if (pdata->coord[t_id].action == SEC_TS_COORDINATE_ACTION_PRESS) {
		coord_report(pdata, t_id);
		if ((pdata->touch_count == 1) && !IS_ERR_OR_NULL(&pdata->interrupt_notify_work.work)) {
			if (pdata->interrupt_notify_work.work.func && list_empty(&pdata->interrupt_notify_work.work.entry))
				schedule_work(&pdata->interrupt_notify_work.work);
		}
		coord_log(pdata, t_id, SEC_TS_COORDINATE_ACTION_PRESS);
	} else if (pdata->coord[t_id].action == SEC_TS_COORDINATE_ACTION_MOVE) {
		if (pdata->prev_coord[t_id].action == SEC_TS_COORDINATE_ACTION_NONE
				|| pdata->prev_coord[t_id].action == SEC_TS_COORDINATE_ACTION_RELEASE) {
			pdata->coord[t_id].action = SEC_TS_COORDINATE_ACTION_PRESS;
			coord_report(pdata, t_id);
			coord_log(pdata, t_id, SEC_TS_COORDINATE_ACTION_MOVE);
		} else {
			coord_report(pdata, t_id);
			if (pdata->mode.type.debug & SEC_TS_DEBUG_PRINT_MOVE_EVENT)
				coord_log(pdata, t_id, SEC_TS_COORDINATE_ACTION_MOVE);
		}
	} else {
		input_dbg(true, pdata->dev,
				"%s: do not support coordinate action(%d)\n",
				__func__, pdata->coord[t_id].action);
	}

	if ((pdata->coord[t_id].action == SEC_TS_COORDINATE_ACTION_PRESS)
			|| (pdata->coord[t_id].action == SEC_TS_COORDINATE_ACTION_MOVE)) {
		if (pdata->coord[t_id].ttype != pdata->prev_coord[t_id].ttype) {
			input_info(true, pdata->dev, "%s : tID:%d ttype(%x->%x)\n",
					__func__, pdata->coord[t_id].id,
					pdata->prev_coord[t_id].ttype, pdata->coord[t_id].ttype);
		}

		pdata->peak_coord[t_id].major = max(pdata->peak_coord[t_id].major, pdata->prev_coord[t_id].major);
		pdata->peak_coord[t_id].minor = max(pdata->peak_coord[t_id].minor, pdata->prev_coord[t_id].minor);
		pdata->peak_coord[t_id].noise_level = max(pdata->peak_coord[t_id].noise_level, pdata->prev_coord[t_id].noise_level);
		pdata->peak_coord[t_id].max_strength = max(pdata->peak_coord[t_id].max_strength, pdata->prev_coord[t_id].max_strength);
		pdata->peak_coord[t_id].freq1_noise_level = max(pdata->peak_coord[t_id].freq1_noise_level, pdata->prev_coord[t_id].freq1_noise_level);
		pdata->peak_coord[t_id].freq2_noise_level = max(pdata->peak_coord[t_id].freq2_noise_level, pdata->prev_coord[t_id].freq2_noise_level);
		pdata->peak_coord[t_id].freq3_noise_level = max(pdata->peak_coord[t_id].freq3_noise_level, pdata->prev_coord[t_id].freq3_noise_level);
		pdata->peak_coord[t_id].hover_id_num = max(pdata->peak_coord[t_id].hover_id_num, pdata->prev_coord[t_id].hover_id_num);
		pdata->peak_coord[t_id].node_count = max(pdata->peak_coord[t_id].node_count, pdata->prev_coord[t_id].node_count);
	}

	pdata->fill_slot = true;
}
EXPORT_SYMBOL(sec_ts_coord_event_fill_slot);

static void coord_report(sec_input_platform_data *pdata, u8 t_id)
{
	int action = pdata->coord[t_id].action;

	if (action == SEC_TS_COORDINATE_ACTION_RELEASE) {
		input_mt_slot(pdata->input_dev, t_id);
		input_mt_report_slot_state(pdata->input_dev, MT_TOOL_FINGER, 0);

		pdata->palm_flag &= ~(1 << t_id);

		if (pdata->touch_count > 0)
			pdata->touch_count--;
		if (pdata->touch_count == 0) {
			input_report_key(pdata->input_dev, BTN_TOUCH, 0);
			input_report_key(pdata->input_dev, BTN_TOOL_FINGER, 0);
			pdata->hw_param.check_multi = 0;
			pdata->print_info_cnt_release = 0;
			pdata->palm_flag = 0;
		}
		if (pdata->blocking_palm)
			input_report_key(pdata->input_dev, BTN_PALM, 0);
		else
			input_report_key(pdata->input_dev, BTN_PALM, pdata->palm_flag);
	} else if (action == SEC_TS_COORDINATE_ACTION_PRESS || action == SEC_TS_COORDINATE_ACTION_MOVE) {
		if (action == SEC_TS_COORDINATE_ACTION_PRESS) {
			pdata->touch_count++;
			pdata->coord[t_id].p_x = pdata->coord[t_id].x;
			pdata->coord[t_id].p_y = pdata->coord[t_id].y;

			pdata->hw_param.all_finger_count++;
			if ((pdata->touch_count > 4) && (pdata->hw_param.check_multi == 0)) {
				pdata->hw_param.check_multi = 1;
				pdata->hw_param.multi_count++;
			}
		} else {
			/* action == SEC_TS_COORDINATE_ACTION_MOVE */
			pdata->coord[t_id].mcount++;
		}

		input_mt_slot(pdata->input_dev, t_id);
		input_mt_report_slot_state(pdata->input_dev, MT_TOOL_FINGER, 1);
		input_report_key(pdata->input_dev, BTN_TOUCH, 1);
		input_report_key(pdata->input_dev, BTN_TOOL_FINGER, 1);
		if (pdata->blocking_palm)
			input_report_key(pdata->input_dev, BTN_PALM, 0);
		else
			input_report_key(pdata->input_dev, BTN_PALM, pdata->palm_flag);

		input_report_abs(pdata->input_dev, ABS_MT_POSITION_X, pdata->coord[t_id].x);
		input_report_abs(pdata->input_dev, ABS_MT_POSITION_Y, pdata->coord[t_id].y);
		input_report_abs(pdata->input_dev, ABS_MT_TOUCH_MAJOR, pdata->coord[t_id].major);
		input_report_abs(pdata->input_dev, ABS_MT_TOUCH_MINOR, pdata->coord[t_id].minor);
	}
}

void sec_ts_double_tap_event(sec_input_platform_data *pdata)
{
	char buffer[256];

	if (IS_ERR_OR_NULL(pdata))
		return;

	input_info(true, pdata->dev, "%s: Double Tap to wake up", __func__);
	input_report_key(pdata->input_dev, KEY_WAKEUP, 1);
	input_sync(pdata->input_dev);
	input_report_key(pdata->input_dev, KEY_WAKEUP, 0);
	input_sync(pdata->input_dev);

	memset(buffer, 0, sizeof(buffer));
	snprintf(buffer, sizeof(buffer), "RESULT=DOUBLE_TAP");
	sec_input_send_uevent(pdata->sec_dev, NULL, buffer);
}
EXPORT_SYMBOL(sec_ts_double_tap_event);

void sec_ts_store_status_event(sec_input_platform_data *pdata, u8 *event_buff)
{
	struct sec_ts_ic_mode_status ic_mode_status;
	struct sec_input_event_coordinate_protocol *coord = (struct sec_input_event_coordinate_protocol *)event_buff;
	u8 t_id;
	char buffer[256];

	if (IS_ERR_OR_NULL(pdata))
		return;

	ic_mode_status.wet = ((coord->ttype_3_2 << 2 | coord->ttype_1_0) == SEC_TS_TOUCHTYPE_WET);
	ic_mode_status.glove = ((coord->ttype_3_2 << 2 | coord->ttype_1_0) == SEC_TS_TOUCHTYPE_GLOVE);
	ic_mode_status.game = coord->game_mode;
	ic_mode_status.noise = coord->noise_status ? 1 : 0;
	ic_mode_status.data[0] = event_buff[12];
	t_id = coord->tid;

	if (pdata->ic_mode_status.data[0] == ic_mode_status.data[0] && pdata->ic_mode_status.data[1] == ic_mode_status.data[1])
		return;

	memset(buffer, 0, sizeof(buffer));
	snprintf(buffer, sizeof(buffer), "RESULT=EVENT_STATUS,WET=%d,GLOVE=%d,GAME=%d,NOISE=%d,COVER=%d,NOTE=%d,TA=%d,WIRELESS=%d,SIP=%d,LS=%d,PK=%d,CALL=%d,id=%d)",
			ic_mode_status.wet, ic_mode_status.glove, ic_mode_status.game, ic_mode_status.noise,
			ic_mode_status.cover, ic_mode_status.note,
			ic_mode_status.ta, ic_mode_status.wireless,
			ic_mode_status.sip, ic_mode_status.lowsen,
			ic_mode_status.pocket, ic_mode_status.call, t_id);
	sec_input_send_uevent(pdata->sec_dev, NULL, buffer);

	input_info(true, pdata->dev, "EVENT_STATUS: WET:%d GLOVE:%d GAME:%d NOISE:%d COVER:%d NOTE:%d TA:%d WIRELESS:%d SIP:%d LS:%d PK:%d CALL:%d (id:%d)\n",
			ic_mode_status.wet, ic_mode_status.glove, ic_mode_status.game, ic_mode_status.noise,
			ic_mode_status.cover, ic_mode_status.note,
			ic_mode_status.ta, ic_mode_status.wireless,
			ic_mode_status.sip, ic_mode_status.lowsen,
			ic_mode_status.pocket, ic_mode_status.call, t_id);
	memcpy(&pdata->ic_mode_status, &ic_mode_status, sizeof(struct sec_ts_ic_mode_status));
}
EXPORT_SYMBOL(sec_ts_store_status_event);

void coord_log(sec_input_platform_data *pdata, u8 t_id, int action)
{
	location_detect(pdata, t_id);

	if (action == SEC_TS_COORDINATE_ACTION_PRESS)
		coord_log_press(pdata, t_id, "P");
	else if (action == SEC_TS_COORDINATE_ACTION_MOVE)
		coord_log_press(pdata, t_id, "M");
	else if (action == SEC_TS_COORDINATE_ACTION_RELEASE)
		coord_log_release(pdata, t_id, "R");
	else if (action == SEC_TS_COORDINATE_ACTION_FORCE_RELEASE)
		coord_log_release(pdata, t_id, "RA");
	else
		input_info(true, pdata->dev, "%s: unknown action\n", __func__);
}

static void coord_log_press(struct sec_ts_plat_data *pdata, u8 t_id, const char *action)
{
#if !IS_ENABLED(CONFIG_SAMSUNG_PRODUCT_SHIP)
	input_info(true, pdata->dev,
			"[%s] tID:%d.%d x:%d y:%d z:%d M:%d m:%d loc:%s tc:%d type:%X ns:(%x,%d%d) nlvl:%d maxS:%d hid:%d fid:%d fod:%x nlvl1:%d nlvl2:%d nlvl3:%d, ncnt:%d\n",
			action, t_id, input_mt_get_value(&pdata->input_dev->mt->slots[t_id], ABS_MT_TRACKING_ID),
			pdata->coord[t_id].x, pdata->coord[t_id].y, pdata->coord[t_id].z,
			pdata->coord[t_id].major, pdata->coord[t_id].minor,
			pdata->location, pdata->touch_count,
			pdata->coord[t_id].ttype,
			pdata->coord[t_id].noise_status, atomic_read(&pdata->touch_noise_status),
			atomic_read(&pdata->touch_pre_noise_status), pdata->coord[t_id].noise_level,
			pdata->coord[t_id].max_strength, pdata->coord[t_id].hover_id_num,
			pdata->coord[t_id].freq_id, pdata->coord[t_id].fod_debug,
			pdata->coord[t_id].freq1_noise_level, pdata->coord[t_id].freq2_noise_level, pdata->coord[t_id].freq3_noise_level, pdata->coord[t_id].node_count);
#else
	input_info(true, pdata->dev,
			"[%s] tID:%d.%d z:%d M:%d m:%d loc:%s tc:%d type:%X ns:(%x,%d%d) nlvl:%d maxS:%d hid:%d fid:%d fod:%x nlvl1:%d nlvl2:%d nlvl3:%d, ncnt:%d\n",
			action, t_id, input_mt_get_value(&pdata->input_dev->mt->slots[t_id], ABS_MT_TRACKING_ID),
			pdata->coord[t_id].z, pdata->coord[t_id].major,
			pdata->coord[t_id].minor, pdata->location, pdata->touch_count,
			pdata->coord[t_id].ttype,
			pdata->coord[t_id].noise_status, atomic_read(&pdata->touch_noise_status),
			atomic_read(&pdata->touch_pre_noise_status), pdata->coord[t_id].noise_level,
			pdata->coord[t_id].max_strength, pdata->coord[t_id].hover_id_num,
			pdata->coord[t_id].freq_id, pdata->coord[t_id].fod_debug,
			pdata->coord[t_id].freq1_noise_level, pdata->coord[t_id].freq2_noise_level, pdata->coord[t_id].freq3_noise_level, pdata->coord[t_id].node_count);
#endif
}

static void coord_log_release(struct sec_ts_plat_data *pdata, u8 t_id, const char *action)
{
#if !IS_ENABLED(CONFIG_SAMSUNG_PRODUCT_SHIP)
	input_info(true, pdata->dev,
			"[%s] tID:%d loc:%s dd:%d,%d mc:%d tc:%d lx:%d ly:%d p:%d max(M:%d m:%d) ns:(%x,%d%d) nlvl:%d maxS:%d hid:%d fid:%d fod:%x nlvl1:%d nlvl2:%d nlvl3:%d, ncnt:%d\n",
			action, t_id, pdata->location,
			pdata->coord[t_id].x - pdata->coord[t_id].p_x,
			pdata->coord[t_id].y - pdata->coord[t_id].p_y,
			pdata->coord[t_id].mcount, pdata->touch_count,
			pdata->coord[t_id].x, pdata->coord[t_id].y,
			pdata->coord[t_id].palm_count, pdata->peak_coord[t_id].major, pdata->peak_coord[t_id].minor,
			pdata->coord[t_id].noise_status, atomic_read(&pdata->touch_noise_status),
			atomic_read(&pdata->touch_pre_noise_status), pdata->peak_coord[t_id].noise_level,
			pdata->peak_coord[t_id].max_strength, pdata->peak_coord[t_id].hover_id_num,
			pdata->coord[t_id].freq_id, pdata->coord[t_id].fod_debug,
			pdata->peak_coord[t_id].freq1_noise_level, pdata->peak_coord[t_id].freq2_noise_level, pdata->peak_coord[t_id].freq3_noise_level, pdata->peak_coord[t_id].node_count);
#else
	input_info(true, pdata->dev,
			"[%s] tID:%d loc:%s dd:%d,%d mc:%d tc:%d p:%d max(M:%d m:%d) ns:(%x,%d%d) nlvl:%d maxS:%d hid:%d fid:%d fod:%x nlvl1:%d nlvl2:%d nlvl3:%d, ncnt:%d\n",
			action, t_id, pdata->location,
			pdata->coord[t_id].x - pdata->coord[t_id].p_x,
			pdata->coord[t_id].y - pdata->coord[t_id].p_y,
			pdata->coord[t_id].mcount, pdata->touch_count,
			pdata->coord[t_id].palm_count, pdata->peak_coord[t_id].major, pdata->peak_coord[t_id].minor,
			pdata->coord[t_id].noise_status, atomic_read(&pdata->touch_noise_status),
			atomic_read(&pdata->touch_pre_noise_status), pdata->peak_coord[t_id].noise_level,
			pdata->peak_coord[t_id].max_strength, pdata->peak_coord[t_id].hover_id_num,
			pdata->coord[t_id].freq_id, pdata->coord[t_id].fod_debug,
			pdata->peak_coord[t_id].freq1_noise_level, pdata->peak_coord[t_id].freq2_noise_level, pdata->peak_coord[t_id].freq3_noise_level, pdata->peak_coord[t_id].node_count);
#endif
}
/************************************************************
 *  720  * 1480 : <48 96 60>
 * indicator: 24dp navigator:48dp edge:60px dpi=320
 * 1080  * 2220 :  4096 * 4096 : <133 266 341>  (approximately value)
 ************************************************************/
static void location_detect(struct sec_ts_plat_data *pdata, int t_id)
{
	int x = pdata->coord[t_id].x, y = pdata->coord[t_id].y;

	memset(pdata->location, 0x00, SEC_TS_LOCATION_DETECT_SIZE);

	if (x < pdata->area_edge)
		strlcat(pdata->location, "E.", SEC_TS_LOCATION_DETECT_SIZE);
	else if (x < (pdata->ic_info.max_x - pdata->area_edge))
		strlcat(pdata->location, "C.", SEC_TS_LOCATION_DETECT_SIZE);
	else
		strlcat(pdata->location, "e.", SEC_TS_LOCATION_DETECT_SIZE);

	if (y < pdata->area_indicator)
		strlcat(pdata->location, "S", SEC_TS_LOCATION_DETECT_SIZE);
	else if (y < (pdata->ic_info.max_y - pdata->area_navigation))
		strlcat(pdata->location, "C", SEC_TS_LOCATION_DETECT_SIZE);
	else
		strlcat(pdata->location, "N", SEC_TS_LOCATION_DETECT_SIZE);
}

MODULE_DESCRIPTION("Samsung input common reportdata");
MODULE_LICENSE("GPL");
