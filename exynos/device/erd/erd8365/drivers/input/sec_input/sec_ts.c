// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "sec_ts.h"
#include "sec_input_common.h"

static enum sec_input_error get_power_supply(struct device *dev)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;
	enum sec_input_error ret;

	if (!pdata->psy)
		pdata->psy = power_supply_get_by_name("battery");

	if (!pdata->psy) {
		input_err(true, pdata->dev, "%s: cannot find power supply\n", __func__);
		return SEC_ERROR;
	}

	ret = power_supply_get_property(pdata->psy, POWER_SUPPLY_PROP_TEMP, &pdata->psy_value);
	if (ret < 0) {
		input_err(true, dev, "%s: couldn't get temperature value, ret:%d\n", __func__, ret);
		return SEC_ERROR;
	}

	return SEC_SUCCESS;
}

static enum sec_input_error temperature_state_check(struct device *dev,
						enum set_temperature_state state)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;

	switch (state) {
	case SEC_INPUT_SET_TEMPERATURE_FORCE:
		return SEC_FORCE;
	case SEC_INPUT_SET_TEMPERATURE_NORMAL:
		if (pdata->touch_count) {
			pdata->tsp_temperature_data_skip = true;
			input_err(true, dev, "%s: skip, t_cnt(%d)\n",
				__func__, pdata->touch_count);
			return SEC_SKIP;
		}
		break;
	case SEC_INPUT_SET_TEMPERATURE_IN_IRQ:
		if (pdata->touch_count != 0 || pdata->tsp_temperature_data_skip == false)
			return SEC_SKIP;
		break;
	default:
		input_err(true, dev, "%s: invalid param %d\n", __func__, state);
		return SEC_ERROR;
	}

	return SEC_SUCCESS;
}

static enum sec_input_error temperature_data(struct device *dev, int force)
{
	struct sec_ts_plat_data *pdata = dev->platform_data;
	enum sec_input_error ret;
	u8 temperature_data;

	temperature_data = (u8)(pdata->psy_value.intval / 10);

	if (force || pdata->tsp_temperature_data != temperature_data) {
		ret = pdata->set_temperature(dev, temperature_data);
		if (ret < 0) {
			input_err(true, dev, "%s: failed to write temperature %u, ret=%d\n",
			__func__, temperature_data, ret);
			return SEC_ERROR;
		}

		pdata->tsp_temperature_data = temperature_data;
		input_info(true, dev, "%s set temperature:%u\n", __func__, temperature_data);
	} else {
		input_dbg(true, dev, "%s skip temperature:%u\n", __func__, temperature_data);
	}

	return SEC_SUCCESS;
}

enum sec_input_error sec_ts_set_temperature(sec_input_platform_data *pdata, int state)
{
	struct device *dev = pdata->dev;
	int ret = 0;
	enum sec_input_error state_result = SEC_ERROR;

	if (pdata->set_temperature == NULL) {
		input_dbg(false, dev, "%s: vendor function is not allocated\n", __func__);
		return SEC_ERROR;
	}

	state_result = temperature_state_check(dev, state);
	if (state_result == SEC_SKIP || state_result == SEC_ERROR) {
		input_dbg(false, dev, "%s: state check %s t_cnt:%d\n", __func__,
		state_result == SEC_SKIP ? "skip" : "failed", pdata->touch_count);
		return state_result;
	}

	pdata->tsp_temperature_data_skip = false;
	ret = get_power_supply(dev);
	if (ret == SEC_ERROR) {
		input_err(true, dev, "%s: couldn't get temperature value, ret:%d\n", __func__, ret);
		return ret;
	}

	return temperature_data(dev, state_result);
}
EXPORT_SYMBOL(sec_ts_set_temperature);

int sec_ts_get_battery_temperature(sec_input_platform_data *pdata, u8 *temperature)
{
	int ret = 0;

	ret = get_power_supply(pdata->dev);
	if (ret == SEC_ERROR) {
		input_err(true, pdata->dev, "%s: couldn't get temperature value, ret:%d\n", __func__, ret);
		return ret;
	}

	*temperature = (u8)(pdata->psy_value.intval / 10);

	return ret;
}
EXPORT_SYMBOL(sec_ts_get_battery_temperature);

bool sec_ts_need_ic_off(struct sec_ts_plat_data *pdata)
{
	bool lpm = pdata->mode.type.lowpower || pdata->mode.type.ear_detect || pdata->mode.on.pocket || pdata->mode.on.fod_lowpower ||
			pdata->support_always_on || pdata->support_touchscreen_lid_switch;

	return (sec_ts_need_fold_off(pdata->fold) || !lpm);
}
EXPORT_SYMBOL(sec_ts_need_ic_off);

bool sec_ts_need_fw_update(struct sec_ts_plat_data *pdata)
{
	u8 *ver_ic = pdata->img_version_of_ic;
	u8 *ver_bin = pdata->img_version_of_bin;
	int i;

	pdata->use_common_update_check = true;

	input_info(true, pdata->dev,
			"%s: [BIN] %02X%02X%02X%02X | [IC] %02X%02X%02X%02X | bringup %d\n",
			__func__, ver_bin[SEC_INPUT_FW_IC_VER], ver_bin[SEC_INPUT_FW_VER_PROJECT_ID],
			ver_bin[SEC_INPUT_FW_MODULE_VER], ver_bin[SEC_INPUT_FW_VER],
			ver_ic[SEC_INPUT_FW_IC_VER], ver_ic[SEC_INPUT_FW_VER_PROJECT_ID],
			ver_ic[SEC_INPUT_FW_MODULE_VER], ver_ic[SEC_INPUT_FW_VER], pdata->bringup);

	if (pdata->bringup == BRINGUP_SKIP_FW_UPDATE_WITH_REQUEST_FW) {
		input_info(true, pdata->dev, "%s: skip update: bringup %d\n", __func__, pdata->bringup);
		return false;
	}

	if (pdata->bringup == BRINGUP_FW_UPDATE_ALWAYS) {
		input_info(true, pdata->dev, "%s: force update: bringup %d\n", __func__, pdata->bringup);
		return true;
	}

	/* check f/w version		-> when mistmatched
	 * ver[0] : IC version		-> skip update
	 * ver[1] : Project ID		-> need update
	 * ver[2] : Module version	-> skip update
	 * ver[3] : Firmware version	-> version compare
	 */
	for (i = SEC_INPUT_FW_IC_VER; i < SEC_INPUT_FW_INDEX_MAX; i++) {
		if (ver_ic[i] != ver_bin[i]) {
			if (pdata->bringup == BRINGUP_FW_UPDATE_WHEN_VERSION_MISMATCH) {
				input_info(true, pdata->dev, "%s: need update: bringup %d\n",
						__func__, pdata->bringup);
				return true;
			} else if (i == SEC_INPUT_FW_IC_VER || i == SEC_INPUT_FW_MODULE_VER) {
				input_info(true, pdata->dev, "%s: skip update: ic/module mismatched\n", __func__);
				return false;
			} else if (i == SEC_INPUT_FW_VER_PROJECT_ID) {
				input_info(true, pdata->dev, "%s: need update: project id mismatched\n", __func__);
				return true;
			} else if (ver_ic[SEC_INPUT_FW_VER] < ver_bin[SEC_INPUT_FW_VER]) {
				input_info(true, pdata->dev, "%s: need update: ic fw is not latest\n", __func__);
				return true;
			}
		}
	}

	input_info(true, pdata->dev, "%s: no need to update\n", __func__);
	return false;
}
EXPORT_SYMBOL(sec_ts_need_fw_update);

bool sec_ts_is_secure_mode(struct sec_ts_plat_data *pdata)
{
	if (!pdata)
		return false;

#if IS_ENABLED(CONFIG_INPUT_SEC_SECURE_TOUCH)
	if (atomic_read(&pdata->secure_enabled) == SECURE_TOUCH_ENABLE) {
		input_err(true, pdata->dev, "%s: secure touch enabled\n", __func__);
		return true;
	}
#if IS_ENABLED(CONFIG_INPUT_SEC_TRUSTED_TOUCH)
	if (!IS_ERR_OR_NULL(pdata->pvm)) {
		if (atomic_read(&pdata->pvm->trusted_touch_enabled) != 0) {
			input_err(true, pdata->dev, "%s: TVM is enabled\n", __func__);
			return true;
		}
		if (atomic_read(&pdata->pvm->trusted_touch_transition) != 0) {
			input_err(true, pdata->dev, "%s: trusted touch transition in progress\n", __func__);
			return true;
		}
	}
#endif
#endif
	return false;
}
EXPORT_SYMBOL(sec_ts_is_secure_mode);

void sec_ts_print_info(sec_input_platform_data *pdata, struct sec_tclm_data *tdata)
{
	unsigned int irq = gpio_to_irq(pdata->irq_gpio);
	struct irq_desc *desc = irq_to_desc(irq);
	char tclm_buff[INPUT_TCLM_LOG_BUF_SIZE] = { 0 };
	char fw_ver_prefix[7] = { 0 };
	char charger_buff[10] = { 0 };

	pdata->print_info_cnt_open++;

	if (pdata->print_info_cnt_open > 0xfff0)
		pdata->print_info_cnt_open = 0;

	if (pdata->touch_count == 0)
		pdata->print_info_cnt_release++;

#if IS_ENABLED(CONFIG_INPUT_TOUCHSCREEN_TCLMV2)
	if (tdata && (tdata->tclm_level == TCLM_LEVEL_NOT_SUPPORT))
		snprintf(tclm_buff, sizeof(tclm_buff), "");
	else if (tdata && tdata->tclm_string)
		snprintf(tclm_buff, sizeof(tclm_buff), "C%02XT%04X.%4s%s Cal_flag:%d fail_cnt:%d",
			tdata->nvdata.cal_count, tdata->nvdata.tune_fix_ver,
			tdata->tclm_string[tdata->nvdata.cal_position].f_name,
			(tdata->tclm_level == TCLM_LEVEL_LOCKDOWN) ? ".L" : " ",
			tdata->nvdata.cal_fail_flag, tdata->nvdata.cal_fail_cnt);
	else
		snprintf(tclm_buff, sizeof(tclm_buff), "TCLM data is empty");
#else
	snprintf(tclm_buff, sizeof(tclm_buff), "");
#endif

	if (pdata->ic_info.prefix[0] != 0)
		snprintf(fw_ver_prefix, sizeof(fw_ver_prefix), "%.2s%02X%02X",
				pdata->ic_info.prefix, pdata->img_version_of_ic[0], pdata->img_version_of_ic[1]);

	if (pdata->support_vbus_notifier)
		snprintf(charger_buff, sizeof(charger_buff), "chg:%d ", pdata->charger_flag);

#if IS_ENABLED(CONFIG_INPUT_SEC_TRUSTED_TOUCH)
	if (IS_ERR_OR_NULL(pdata->pvm)) {
		input_info(true, pdata->dev, "%s: pvm is null\n", __func__);
		return;
	}
	if (atomic_read(&pdata->pvm->trusted_touch_enabled) != 1)
#endif
	input_info(true, pdata->dev,
			"tc:%d noise:%d/%d ext_n:%d wet:%d %swc:%d(f:%d) lp:%x ic:%04X irqd:%d int:%d glove:%d ED:%d PK:%d LS:%d// v:%s%02X%02X %s chk:%d // tmp:%d // #%d %d\n",
			pdata->touch_count,
			atomic_read(&pdata->touch_noise_status), atomic_read(&pdata->touch_pre_noise_status),
			pdata->mode.on.dex, pdata->ic_current.wet,
			charger_buff, pdata->mode.on.force_wirelesscharging, pdata->mode.type.wireless_charging,
			pdata->mode.type.lowpower, pdata->ic_current.status,
			desc->depth, gpio_get_value(pdata->irq_gpio),
			pdata->mode.on.glove,
			pdata->mode.type.ear_detect, pdata->mode.on.pocket, pdata->mode.type.low_sensitivity,
			fw_ver_prefix, pdata->img_version_of_ic[2], pdata->img_version_of_ic[3],
			tclm_buff, pdata->hw_param.checksum_result,
			pdata->tsp_temperature_data,
			pdata->print_info_cnt_open, pdata->print_info_cnt_release);
}
EXPORT_SYMBOL(sec_ts_print_info);

void sec_ts_set_grip_type(sec_input_platform_data *pdata, u8 set_type)
{
	u8 mode = G_NONE;

	if (pdata->set_grip_data == NULL) {
		input_dbg(true, pdata->dev, "%s: vendor function is not allocated\n", __func__);
		return;
	}

	input_info(true, pdata->dev, "%s: re-init grip(%d), edh:%d, edg:%d, lan:%d\n", __func__,
			set_type, pdata->grip_data.edgehandler_direction,
			pdata->grip_data.edge_range, pdata->grip_data.landscape_mode);

	if (pdata->grip_data.edgehandler_direction != 0)
		mode |= G_SET_EDGE_HANDLER;

	if (set_type == GRIP_ALL_DATA) {
		/* edge */
		if (pdata->grip_data.edge_range != 60)
			mode |= G_SET_EDGE_ZONE;

		/* dead zone default 0 mode, 32 */
		if (pdata->grip_data.landscape_mode == 1)
			mode |= G_SET_LANDSCAPE_MODE;
		else
			mode |= G_SET_NORMAL_MODE;
	}

	if (mode)
		pdata->set_grip_data(pdata->dev, mode);
}
EXPORT_SYMBOL(sec_ts_set_grip_type);

static bool store_grip_data_cmd_verify(struct sec_ts_plat_data *pdata, int *cmd_param)
{
	if (cmd_param[0] < 0
	|| cmd_param[1] < 0
		|| cmd_param[2] < 0
		|| cmd_param[3] < 0
		|| cmd_param[4] < 0
		|| cmd_param[5] < 0
		|| cmd_param[6] < 0) {
		input_err(true, pdata->dev, "%s: cmd1 is abnormal data:%d %d %d %d %d %d %d\n",
				__func__, cmd_param[0], cmd_param[1], cmd_param[2], cmd_param[3],
				cmd_param[4], cmd_param[5], cmd_param[6]);
		return false;
	}
	return true;
}

static int store_grip_data_edge(struct sec_ts_plat_data *pdata, int *cmd_param)
{
	if (!store_grip_data_cmd_verify(pdata, cmd_param))
		return SEC_ERROR;

	if (cmd_param[0] == 0) {
		pdata->grip_data.edgehandler_direction = 0;
		input_info(true, pdata->dev, "%s: [edge handler] clear\n", __func__);
	} else if (cmd_param[0] < 5) {
		pdata->grip_data.edgehandler_direction = cmd_param[0];
		pdata->grip_data.edgehandler_start_y = cmd_param[1];
		pdata->grip_data.edgehandler_end_y = cmd_param[2];
		input_info(true, pdata->dev, "%s: [edge handler] dir:%d, range:%d,%d\n", __func__,
				pdata->grip_data.edgehandler_direction,
				pdata->grip_data.edgehandler_start_y,
				pdata->grip_data.edgehandler_end_y);
	} else {
		input_err(true, pdata->dev, "%s: [edge handler] cmd1 is abnormal, %d\n", __func__, cmd_param[0]);
		return SEC_ERROR;
	}

	return G_NONE | G_SET_EDGE_HANDLER;
}

static int store_grip_data_portrait(struct sec_ts_plat_data *pdata, int *cmd_param)
{
	int mode = G_NONE;

	if (!store_grip_data_cmd_verify(pdata, cmd_param))
		return SEC_ERROR;

	if (pdata->grip_data.edge_range != cmd_param[0])
		mode = mode | G_SET_EDGE_ZONE;
	pdata->grip_data.edge_range = cmd_param[0];
	pdata->grip_data.deadzone_up_x = cmd_param[1];
	pdata->grip_data.deadzone_dn_x = cmd_param[2];
	pdata->grip_data.deadzone_y = cmd_param[3];
	/* 3rd reject zone */
	pdata->grip_data.deadzone_dn2_x = cmd_param[4];
	pdata->grip_data.deadzone_dn_y = cmd_param[5];
	mode |= G_SET_NORMAL_MODE;

	if (pdata->grip_data.landscape_mode == 1) {
		pdata->grip_data.landscape_mode = 0;
		mode |= G_CLR_LANDSCAPE_MODE;
	}

	/*
	 * w means width of divided by 3 zone (X1, X2, X3)
	 * h means height of divided by 3 zone (Y1, Y2) - y coordinate which is the point of divide line
	 */
	input_info(true, pdata->dev, "%s: [%sportrait] grip:%d | reject w:%d/%d/%d, h:%d/%d\n",
		__func__, (mode & G_CLR_LANDSCAPE_MODE) ? "landscape->" : "",
		pdata->grip_data.edge_range, pdata->grip_data.deadzone_up_x,
		pdata->grip_data.deadzone_dn_x, pdata->grip_data.deadzone_dn2_x,
		pdata->grip_data.deadzone_y, pdata->grip_data.deadzone_dn_y);

	return mode;
}

static int store_grip_data_landscape(struct sec_ts_plat_data *pdata, int *cmd_param)
{
	if (!store_grip_data_cmd_verify(pdata, cmd_param))
		return SEC_ERROR;


	if (cmd_param[0] == 0) {
		pdata->grip_data.landscape_mode = 0;
		input_info(true, pdata->dev, "%s: [landscape] clear\n", __func__);
		return G_NONE | G_CLR_LANDSCAPE_MODE;
	} else if (cmd_param[0] == 1) {
		pdata->grip_data.landscape_mode = 1;
		pdata->grip_data.landscape_edge = cmd_param[1];
		pdata->grip_data.landscape_deadzone = cmd_param[2];
		pdata->grip_data.landscape_top_deadzone = cmd_param[3];
		pdata->grip_data.landscape_bottom_deadzone = cmd_param[4];
		pdata->grip_data.landscape_top_gripzone = cmd_param[5];
		pdata->grip_data.landscape_bottom_gripzone = cmd_param[6];
		/*
		 * v means width of grip/reject zone of vertical both edge side
		 * h means height of grip/reject zone of horizontal top/bottom side (top/bottom)
		 */
		input_info(true, pdata->dev, "%s: [landscape] grip v:%d, h:%d/%d | reject v:%d, h:%d/%d\n",
				__func__, pdata->grip_data.landscape_edge,
				pdata->grip_data.landscape_top_gripzone, pdata->grip_data.landscape_bottom_gripzone,
				pdata->grip_data.landscape_deadzone, pdata->grip_data.landscape_top_deadzone,
				pdata->grip_data.landscape_bottom_deadzone);
		return G_NONE | G_SET_LANDSCAPE_MODE;
	}

	input_err(true, pdata->dev, "%s: [landscape] cmd1 is abnormal, %d\n", __func__, cmd_param[0]);
	return SEC_ERROR;
}

int sec_ts_store_grip_data(sec_input_platform_data *pdata, int *cmd_param)
{
	int mode = G_NONE;

	if (!pdata)
		return SEC_ERROR;

	if (cmd_param[0] == 0) {
		mode = store_grip_data_edge(pdata, &cmd_param[1]);
	} else if (cmd_param[0] == 1) {
		mode = store_grip_data_portrait(pdata, &cmd_param[1]);
	} else if (cmd_param[0] == 2) {
		mode = store_grip_data_landscape(pdata, &cmd_param[1]);
	} else {
		input_err(true, pdata->dev, "%s: cmd0 is abnormal, %d", __func__, cmd_param[0]);
		return SEC_ERROR;
	}

	return mode;
}

void sec_ts_check_irq_fault(sec_input_platform_data *pdata)
{
	pdata->irq_empty_count++;
	if (pdata->irq_empty_count % 10 == 1)
		input_info(true, pdata->dev, "%s: event buffer is empty(%d)\n", __func__, pdata->irq_empty_count);
#if IS_ENABLED(CONFIG_SEC_ABC)
	if (pdata->irq_empty_count >= 100) {
		pdata->irq_empty_count = 0;
		sec_abc_send_event(GET_INT_ABC_TYPE(pdata->fold));
	}
#endif
}
EXPORT_SYMBOL(sec_ts_check_irq_fault);

void sec_ts_set_fod_info(sec_input_platform_data *pdata, int vi_x, int vi_y, int vi_size, int vi_event)
{
	int byte_size = vi_x * vi_y / 8;

	if (vi_x * vi_y % 8)
		byte_size++;

	if (vi_size >= SEC_TS_MAX_STR)
		vi_size = SEC_TS_MAX_STR - 1;

	pdata->fod_data.vi_x = vi_x;
	pdata->fod_data.vi_y = vi_y;
	pdata->fod_data.vi_size = vi_size;
	pdata->fod_data.vi_event = vi_event;

	if (byte_size != vi_size)
		input_err(true, pdata->dev, "%s: NEED TO CHECK! vi size %d maybe wrong (byte size should be %d)\n",
				__func__, vi_size, byte_size);

	input_info(true, pdata->dev, "%s: vi_event:%d, x:%d, y:%d, size:%d\n",
			__func__, pdata->fod_data.vi_event, pdata->fod_data.vi_x, pdata->fod_data.vi_y,
			pdata->fod_data.vi_size);
}
EXPORT_SYMBOL(sec_ts_set_fod_info);

ssize_t sec_ts_get_fod_info(sec_input_platform_data *pdata, char *buf)
{
	if (!pdata->support_fod) {
		input_err(true, pdata->dev, "%s: fod is not supported\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "NA");
	}

	if (pdata->ic_info.num_x <= 0 || pdata->ic_info.num_y <= 0) {
		input_err(true, pdata->dev, "%s: x/y node num value is wrong\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "NG");
	}

	input_info(true, pdata->dev, "%s: x:%d/%d, y:%d/%d, size:%d\n",
			__func__, pdata->fod_data.vi_x, pdata->ic_info.num_x,
			pdata->fod_data.vi_y, pdata->ic_info.num_y, pdata->fod_data.vi_size);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d,%d,%d,%d,%d",
			pdata->fod_data.vi_x, pdata->fod_data.vi_y,
			pdata->fod_data.vi_size, pdata->ic_info.num_y, pdata->ic_info.num_y);
}

bool sec_ts_set_fod_rect(sec_input_platform_data *pdata, int *rect_data)
{
	int i;

	pdata->fod_data.set_val = 1;

	if (rect_data[0] <= 0 || rect_data[1] <= 0 || rect_data[2] <= 0 || rect_data[3] <= 0)
		pdata->fod_data.set_val = 0;

	if (pdata->fod_data.set_val)
		for (i = 0; i < 4; i++)
			pdata->fod_data.rect_data[i] = rect_data[i];

	return pdata->fod_data.set_val;
}

static bool verify_wirelesscharger_mode(enum wireless_charger_param mode)
{
	switch (mode) {
	case TYPE_WIRELESS_CHARGER_NONE:
	case TYPE_WIRELESS_CHARGER:
	case TYPE_WIRELESS_BATTERY_PACK:
		return true;
	default:
		return false;
	}
}

static enum sec_input_error force_wirelesscharger_mode(struct sec_ts_plat_data *pdata, enum wireless_charger_param mode)
{
	if (mode == TYPE_WIRELESS_CHARGER_NONE) {
		pdata->mode.on.force_wirelesscharging = false;
		input_err(true, pdata->dev,
				"%s: force enable off\n", __func__);
		return SEC_SKIP;
	}

	pdata->mode.on.force_wirelesscharging = true;
	pdata->mode.type.wireless_charging = mode & 0xFF;

	return SEC_SUCCESS;
}
/*
 * wireless_charger_param mode : wireless charger
 * int force: During factory test, if force is true, it will pretend to be wirelesscharging regardless of wireless_charger_param.
 */
enum sec_input_error sec_ts_check_wirelesscharger(sec_input_platform_data *pdata, enum wireless_charger_param mode, int force)
{

	if (!verify_wirelesscharger_mode(mode)) {
		input_err(true, pdata->dev,
				"%s: invalid param %d\n", __func__, mode);
		return SEC_ERROR;
	}

	if (force)
		return force_wirelesscharger_mode(pdata, mode);

	if (pdata->mode.on.force_wirelesscharging == true) {
		input_err(true, pdata->dev,
				"%s: [force enable] skip %d\n", __func__, mode);
		return SEC_SKIP;
	}

	pdata->mode.type.wireless_charging = mode & 0xFF;

	return SEC_SUCCESS;
}

MODULE_DESCRIPTION("Samsung TouchScreen functions");
MODULE_LICENSE("GPL");
