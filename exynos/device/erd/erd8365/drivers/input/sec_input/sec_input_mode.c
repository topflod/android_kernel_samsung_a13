// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "sec_input_common.h"
#include "sec_ts.h"
#include "sec_input_mode.h"
#include "sec_ts_rawdata.h"

void sec_common_run(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	switch (cmd_index) {
	case SEC_COMMON_IC_ON:
		if (pdata->start_device(vendor_of_sec_device(pdata->sec_dev)) != SEC_SUCCESS)
			sec->cmd_state = SEC_CMD_STATUS_FAIL;

		pdata->init(vendor_of_sec_device(pdata->sec_dev));
		break;
	case SEC_COMMON_IC_OFF:
		if (pdata->stop_device(vendor_of_sec_device(pdata->sec_dev)) != SEC_SUCCESS)
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
		break;
	case SEC_COMMON_BLOCK_PALM:
		if (!pdata->rawdata.support) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return;
		}
		pdata->blocking_palm = sec->cmd_param[0];
		break;
	case SEC_COMMON_DEBUG:
		pdata->mode.type.debug = sec->cmd_param[0];
		sec->cmd_state = SEC_CMD_STATUS_WAITING;
		break;
	case SEC_COMMON_FOD_LP:
		if (!pdata->support_fod_lp_mode) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return;
		}
		if (!!sec->cmd_param[0])
			pdata->mode.on.fod_lowpower = 1;
		else
			pdata->mode.on.fod_lowpower = 0;
		break;
	case SEC_COMMON_ALWAYS_LPM:
		if (IS_NOT_FOLD_DEV(pdata->fold)) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return;
		}

		if (sec->cmd_param[0] < 0 || sec->cmd_param[0] > 1) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
			return;
		}

		pdata->always_lpm = sec->cmd_param[0];
		sec_ts_refresh_fold_state(pdata->fold);
		break;
	default:
		input_info(true, pdata->sec_dev, "%s:%d not support.\n", __func__, cmd_index);
		return;
	}
	input_info(true, pdata->sec_dev, "%s: %s: %d\n", __func__, cmd_name, sec->cmd_state);
}

void sec_common_read(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_cmd *cmd = (struct sec_cmd *)cmd_data;
	sec_input_platform_data *pdata;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int temp = 0;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(cmd);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	switch (cmd_index) {
	case SEC_COMMON_STATUS:
		snprintf(buff, sizeof(buff), "WET:%d,NOISE:%d,FREQ:%d",
			pdata->ic_current.wet, pdata->ic_current.noise, pdata->ic_current.freq_id);
		break;
	case SEC_COMMON_GET_X:
		snprintf(buff, sizeof(buff), "%d", pdata->ic_info.num_x);
		break;
	case SEC_COMMON_GET_Y:
		snprintf(buff, sizeof(buff), "%d", pdata->ic_info.num_y);
		break;
	case SEC_COMMON_VENDOR_NAME:
		snprintf(buff, sizeof(buff), "%s", pdata->ic_info.vendor);
		if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
			sec_cmd_set_cmd_result_all(sec, buff, cmd_name);
		break;
	case SEC_COMMON_IC_NAME:
		snprintf(buff, sizeof(buff), "%s", pdata->ic_info.name);
		if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
			sec_cmd_set_cmd_result_all(sec, buff, cmd_name);
		break;
	case SEC_COMMON_FW_VER_BIN:
#ifdef CONFIG_SEC_FACTORY
		if (!IS_ERR_OR_NULL(sec->get_fw_ver_bin))
			sec->get_fw_ver_bin(sec, cmd_index, 0);
#endif
		if (sec->cmd_state == SEC_CMD_STATUS_OK) {
			snprintf(buff, sizeof(buff), "%s%02X%02X%02X%02X",
					pdata->ic_info.prefix,
					pdata->img_version_of_bin[0], pdata->img_version_of_bin[1],
					pdata->img_version_of_bin[2], pdata->img_version_of_bin[3]);
			if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
				sec_cmd_set_cmd_result_all(sec, buff, cmd_name);
		}
		break;
	case SEC_COMMON_FW_VER_IC:
		if (!IS_ERR_OR_NULL(sec->get_fw_ver_ic))
			sec->get_fw_ver_ic(sec, cmd_index, 0);

		if (sec->cmd_state == SEC_CMD_STATUS_OK) {
			char model[SEC_CMD_STR_LEN] = { 0 };

			snprintf(model, sizeof(model), "%s%02X%02X",
					pdata->ic_info.prefix,
					pdata->img_version_of_ic[0], pdata->img_version_of_ic[1]);
			snprintf(buff, sizeof(buff), "%s%02X%02X",
					model, pdata->img_version_of_ic[2], pdata->img_version_of_ic[3]);
			if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
				sec_cmd_set_cmd_result_all(sec, buff, cmd_name);
				sec_cmd_set_cmd_result_all(sec, model, "FW_MODEL");
			}
		}
		break;
	case SEC_COMMON_RAWDATA_SIZE:
		temp = 0;
		if (pdata->rawdata.use_self_data)
			temp += pdata->ic_info.num_x + pdata->ic_info.num_y;
		temp += pdata->rawdata.custom_size;
		temp += (pdata->ic_info.num_x * pdata->ic_info.num_y);

		snprintf(buff, sizeof(buff), "%d", temp);
		break;
	default:
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		input_info(true, pdata->sec_dev, "%s: %d not support\n", __func__, cmd_index);
		return;
	}
	sec_cmd_set_cmd_result(sec, buff);

	input_info(true, pdata->sec_dev, "%s: %s: %s\n", __func__, cmd_name, buff);
}

int sec_common_save(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, int min, int max)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

	if (sec->cmd_param[0] < min || sec->cmd_param[0] > max) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return SEC_ERROR;
	}

	sec->cmd_state = SEC_CMD_STATUS_OK;
	switch (cmd_index) {
	case SEC_COMMON_GAME:
		pdata->mode.on.game = sec->cmd_param[0];
		break;
	case SEC_COMMON_FAST_RESPONSE:
		pdata->mode.on.fast_response = sec->cmd_param[0];
		break;
	case SEC_COMMON_SNOTE:
		pdata->mode.on.snote = sec->cmd_param[0];
		break;
	case SEC_COMMON_SIP:
		pdata->mode.on.sip = sec->cmd_param[0];
		break;
	case SEC_COMMON_POCKET:
		if (!pdata->support_ear_detect) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}
		pdata->mode.on.pocket = sec->cmd_param[0];
		break;
	case SEC_COMMON_DEADZONE:
		pdata->mode.on.deadzone = sec->cmd_param[0];
		break;
	case SEC_COMMON_SINGLE_TAP:
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_SINGLE_TAP;
		else
			pdata->mode.type.lowpower &= ~SEC_TS_MODE_SPONGE_SINGLE_TAP;
		pdata->mode.on.singletap = sec->cmd_param[0];
		break;
	case SEC_COMMON_AOT:
		if (!pdata->enable_settings_aot) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP;
		else
			pdata->mode.type.lowpower &= ~SEC_TS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP;
		break;
	case SEC_COMMON_AOD:
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_AOD;
		else
			pdata->mode.type.lowpower &= ~SEC_TS_MODE_SPONGE_AOD;
		break;
	case SEC_COMMON_SPAY:
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_SWIPE;
		else
			pdata->mode.type.lowpower &= (~SEC_TS_MODE_SPONGE_SWIPE);
		break;
	case SEC_COMMON_GLOVE:
		if (sec->cmd_param[0])
			pdata->mode.on.glove = true;
		else
			pdata->mode.on.glove = false;
		break;
	case SEC_COMMON_EAR_DETECT:
		if (!pdata->support_ear_detect) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}
		pdata->mode.type.ear_detect = sec->cmd_param[0];
		break;
	case SEC_COMMON_DEX:
		if (sec->cmd_param[1] < 0 || sec->cmd_param[1] > 1) {
			input_err(true, pdata->sec_dev, "%s: not support param\n", __func__);
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
			return SEC_ERROR;
		}
		if (sec->cmd_param[1] == 1)
			pdata->mode.on.dex = true;
		else
			pdata->mode.on.dex = false;
		break;
	case SEC_COMMON_LOW_SENSITIVITY:
		pdata->mode.type.low_sensitivity = sec->cmd_param[0];
#if IS_ENABLED(CONFIG_INPUT_SEC_SECURE_TOUCH)
#if IS_ENABLED(CONFIG_INPUT_SEC_TRUSTED_TOUCH)
		if (atomic_read(&pdata->pvm->trusted_touch_enabled)) {
			input_info(true, pdata->sec_dev, "%s trusted touch is enabled. skip\n", __func__);
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
			return SEC_ERROR;
		}
#endif
#endif
		break;
	case SEC_COMMON_COVER:
		if (sec->cmd_param[0] > 1) {
			pdata->mode.on.cover = true;
			pdata->mode.type.cover = sec->cmd_param[1];
		} else {
			pdata->mode.on.cover = false;
		}
		break;
	case SEC_COMMON_FOD:
		if (!pdata->support_fod) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_PRESS;
		else
			pdata->mode.type.lowpower &= ~SEC_TS_MODE_SPONGE_PRESS;

		pdata->fod_data.press_prop = (sec->cmd_param[1] & 0x01) | ((sec->cmd_param[2] & 0x01) << 1);
		if (pdata->support_fod_control)
			pdata->fod_data.press_prop |= ((sec->cmd_param[3] & 0x3F) << 2);

		input_info(true, pdata->sec_dev, "%s - fod: %s, fast:%s, strict:%s, control:0x%02X, lp:0x%02X\n",
				__func__, sec->cmd_param[0] ? "on" : "off",
				pdata->fod_data.press_prop & 1 ? "on" : "off",
				pdata->fod_data.press_prop & 2 ? "on" : "off",
				(pdata->fod_data.press_prop >> 2),
				pdata->mode.type.lowpower);
		break;
	case SEC_COMMON_FOD_ICON_VISIBLE:
		if (sec->cmd_param[0])
			pdata->mode.on.fod_icon = true;
		else
			pdata->mode.on.fod_icon = false;
		break;
	case SEC_COMMON_2FINGER_TAP:
		if (sec->cmd_param[0])
			pdata->mode.type.lowpower |= SEC_TS_MODE_SPONGE_TWO_FINGER_DOUBLETAP;
		else
			pdata->mode.type.lowpower &= ~SEC_TS_MODE_SPONGE_TWO_FINGER_DOUBLETAP;
		break;
	case SEC_COMMON_REFRESH_RATE:
		if (!pdata->support_refresh_rate_mode) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}

		pdata->mode.type.refresh_rate = sec->cmd_param[0];
		break;
	case SEC_COMMON_PARTICLE_DETECTION:
		if (!pdata->support_particle_detection) {
			sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			return SEC_ERROR;
		}

		pdata->mode.on.particle = sec->cmd_param[0];
		break;
	case SEC_COMMON_LP_TEST:
		pdata->mode.on.lp_test = sec->cmd_param[0];
		break;
	case SEC_COMMON_WIRELESSCHARGING_FREQ:
		pdata->mode.type.wireless_charging_freq = sec->cmd_param[0];
		break;
	default:
		input_info(true, pdata->sec_dev, "%s: not support %d\n", __func__, cmd_index);
		return SEC_ERROR;
	}

	return SEC_SUCCESS;
}

void sec_common_enable(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_cmd *cmd = (struct sec_cmd *)cmd_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(cmd);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	if (cmd_index <= SEC_COMMON_NONE || cmd_index >= SEC_COMMON_MAX)
		return;

	if (sec_cmd_common_op[cmd_index].save_value && sec_cmd_common_op[cmd_index].save_value(device_data) < 0) {
		input_info(true, pdata->sec_dev, "%s: %s: %s\n", __func__, cmd_name, "NG");
		return;
	}

	if (pdata->probe_done) {
		if (!IS_ERR_OR_NULL(cmd->common_vendor_func))
			cmd->common_vendor_func(sec, cmd_index, sec->cmd_param[0]);
		else
			input_info(true, pdata->sec_dev, "%s: %s: Doesn't have vendor function.\n", __func__, cmd_name);
	} else {
		input_info(true, pdata->sec_dev, "%s: %s: probe is not done\n", __func__, cmd_name);
	}

	input_info(true, pdata->sec_dev, "%s: %s: %s\n", __func__, cmd_name, "OK");
}

void sec_folding_change(void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_cmd *cmd = (struct sec_cmd *)cmd_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(cmd);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	if (!pdata->probe_done)
		goto out;

	if (IS_NOT_FOLD_DEV(pdata->fold)) {
		sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		goto out;
	}

	if (sec->cmd_param[0] < 0 || sec->cmd_param[0] > 1) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		goto out;
	}
	sec_ts_set_fold_state(pdata->fold, sec->cmd_param[0]);

	if (!IS_ERR_OR_NULL(cmd->common_vendor_func))
		cmd->common_vendor_func(sec, SEC_COMMON_FOLDING, sec->cmd_param[0]);

	if (!IS_ERR_OR_NULL(pdata->vendor_op.init_data))
		pdata->vendor_op.init_data(pdata->dev, SEC_TS_INIT_IRQ_EMPTY_COUNT);

	sec->cmd_state = SEC_CMD_STATUS_OK;
out:
	input_info(true, pdata->sec_dev, "%s: %s\n", __func__, sec->cmd_state == SEC_CMD_STATUS_OK ? "OK" : "NG");
}

void sec_fod_enable(void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_cmd *cmd = (struct sec_cmd *)cmd_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(cmd);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	if (sec_fod_save(device_data) < 0) {
		input_info(true, pdata->sec_dev, "%s: %s\n", __func__, "NG");
		return;
	}

	mutex_lock(&pdata->enable_mutex);
	if (!atomic_read(&pdata->enabled) && sec_ts_need_ic_off(pdata)) {
		if (sec_input_cmp_ic_status(pdata, CHECK_LPMODE))
			disable_irq_wake(pdata->irq);
		pdata->stop_device(vendor_of_cmd(sec));
	} else {
		cmd->common_vendor_func(sec, SEC_COMMON_FOD, sec->cmd_param[0]);
	}
	mutex_unlock(&pdata->enable_mutex);

	if (sec->cmd_param[0] == 0)
		sec_input_send_gesture_uevent(pdata, SPONGE_EVENT_TYPE_FOD_RELEASE, 540, 2190);

	input_info(true, pdata->sec_dev, "%s: OK\n", __func__);
}

int sec_aod_rect_save(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

#if !defined(CONFIG_SAMSUNG_PRODUCT_SHIP)
	input_info(true, pdata->sec_dev, "%s: w:%d, h:%d, x:%d, y:%d\n",
			__func__, sec->cmd_param[0], sec->cmd_param[1],
			sec->cmd_param[2], sec->cmd_param[3]);
#endif

	pdata->aod_data.rect_data[0] = sec->cmd_param[0];
	pdata->aod_data.rect_data[1] = sec->cmd_param[1];
	pdata->aod_data.rect_data[2] = sec->cmd_param[2];
	pdata->aod_data.rect_data[3] = sec->cmd_param[3];

	sec->cmd_state = SEC_CMD_STATUS_OK;

	return SEC_SUCCESS;
}

int sec_grip_save(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

	pdata->mode.type.grip = sec_ts_store_grip_data(pdata, sec->cmd_param);
	if (pdata->mode.type.grip < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return SEC_ERROR;
	}

	sec->cmd_state = SEC_CMD_STATUS_OK;
	return pdata->mode.type.grip;
}

int sec_wirelesscharging_save(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;
	int ret = 0;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

	input_info(true, pdata->sec_dev, "%s: %d,%d\n", __func__, sec->cmd_param[0], sec->cmd_param[1]);
	ret = sec_ts_check_wirelesscharger(pdata, sec->cmd_param[0], sec->cmd_param[1]);
	if (ret == SEC_ERROR)
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
	else
		sec->cmd_state = SEC_CMD_STATUS_OK;

	return ret;
}

int sec_fod_rect_save(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

	if (!pdata->support_fod) {
		sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		return SEC_ERROR;
	}

	input_info(true, pdata->sec_dev, "%s: l:%d, t:%d, r:%d, b:%d\n",
			__func__, sec->cmd_param[0], sec->cmd_param[1],
			sec->cmd_param[2], sec->cmd_param[3]);

	if (!sec_ts_set_fod_rect(pdata, sec->cmd_param)) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return SEC_ERROR;
	}

	sec->cmd_state = SEC_CMD_STATUS_OK;
	return SEC_SUCCESS;
}

int sec_rawdata_save(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	sec_input_platform_data *pdata;

	SEC_NULL_RETURN_ERR(sec);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN_ERR(pdata);

	if (!pdata->rawdata.support) {
		sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		return SEC_ERROR;
	}
	pdata->rawdata.enable = sec->cmd_param[0];

#if IS_ENABLED(CONFIG_SEC_INPUT_RAWDATA)
	sec_ts_rawdata_buffer_alloc();
#endif

	if (pdata->rawdata.enable && pdata->mode.on.game) {
		input_info(true, pdata->sec_dev, "%s: %d, skip for game mode\n", __func__, sec->cmd_param[0]);
		sec->cmd_state = SEC_CMD_STATUS_OK;
		return SEC_ERROR;
	}

	input_info(true, pdata->sec_dev, "%s: %d\n", __func__, sec->cmd_param[0]);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	return SEC_SUCCESS;
}

int sec_dex_save(void *device_data)
{
	return sec_common_save(SEC_COMMON_DEX, "dex", device_data, EXT_NOISE_MODE_NONE, EXT_NOISE_MODE_MAX);
}

void sec_factory_cmd_result_all(void *device_data, void *cmd_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_cmd *cmd = (struct sec_cmd *)cmd_data;
	struct sec_ts_plat_data *pdata;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(cmd);
	pdata = platform_of_cmd(sec);
	SEC_NULL_RETURN(pdata);

	if (sec_input_cmp_ic_status(pdata, CHECK_POWEROFF)) {
		input_err(true, pdata->dev, "%s: IC is power off\n", __func__);
		sec->cmd_all_factory_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	sec->item_count = 0;
	memset(sec->cmd_result_all, 0x00, SEC_CMD_RESULT_STR_LEN);
	sec->cmd_all_factory_state = SEC_CMD_STATUS_RUNNING;

	sec_common_read(SEC_COMMON_VENDOR_NAME, "IC_VENDOR", device_data, cmd_data);
	sec_common_read(SEC_COMMON_IC_NAME, "IC_NAME", device_data, cmd_data);
	sec_common_read(SEC_COMMON_FW_VER_BIN, "FW_VER_BIN", device_data, cmd_data);
	sec_common_read(SEC_COMMON_FW_VER_IC, "FW_VER_IC", device_data, cmd_data);

	if (!IS_ERR_OR_NULL(cmd->common_vendor_func))
		cmd->common_vendor_func(sec, SEC_COMMON_FACTORY_CMD_RESULT_ALL, 0);

	sec->cmd_all_factory_state = SEC_CMD_STATUS_OK;
	input_info(true, pdata->sec_dev, "%s: %d%s\n", __func__, sec->item_count, sec->cmd_result_all);
}
