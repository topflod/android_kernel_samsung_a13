// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "sec_input_common.h"
#include "sec_ts_fold_handler.h"
#include "sec_ts_active_handler.h"

struct sec_ts_fold {
	struct device *dev;

	int id;
	const char *name;

	bool device_ready;

	int flip_status;
	int flip_status_current;
	int change_flip_status;

	unsigned int flip_mismatch_count;

	struct delayed_work switching_work;
};

bool sec_ts_need_fold_off(struct sec_ts_fold *fold)
{
	struct sec_ts_plat_data *plat_data;

	plat_data = fold->dev->platform_data;
	if (!plat_data) {
		input_err(true, fold->dev, "%s: no platform data\n", __func__);
		return false;
	}

	if (IS_NOT_FOLD_DEV(fold))
		return false;

	if ((fold->id == FOLD_ID_MAIN) &&
		(fold->flip_status_current == FOLD_STATUS_FOLDING) && !plat_data->support_touchscreen_lid_switch)
		return true;

	if ((fold->id == FOLD_ID_SUB) &&
			(fold->flip_status_current == FOLD_STATUS_UNFOLDING) && !plat_data->always_lpm)
		return true;

	return false;
}
EXPORT_SYMBOL(sec_ts_need_fold_off);

void sec_ts_set_fold_state(struct sec_ts_fold *fold, int state)
{
	if (IS_NOT_FOLD_DEV(fold))
		return;

	cancel_delayed_work(&fold->switching_work);
	fold->flip_status_current = state;
	schedule_work(&fold->switching_work.work);
	input_info(true, fold->dev, "%s: [%s] state:%d %sfolding\n",
					__func__, fold->name,
					state, fold->flip_status_current ? "" : "un");
	sec_ts_active_set_folding(state);
}
EXPORT_SYMBOL(sec_ts_set_fold_state);

void sec_ts_refresh_fold_state(struct sec_ts_fold *fold)
{
	if (!fold)
		return;

	sec_ts_set_fold_state(fold, fold->flip_status_current);
}
EXPORT_SYMBOL(sec_ts_refresh_fold_state);


bool sec_ts_is_matched_device_with_display_index(struct sec_ts_fold *fold, int display_index)
{
	if (!fold)
		return true;
	if (fold->id == FOLD_ID_SUB && display_index == 1)
		return true;
	if (fold->id == FOLD_ID_MAIN && display_index == 0)
		return true;
	if (fold->id == FOLD_ID_NONE && display_index == 0)
		return true;
	return false;
}
EXPORT_SYMBOL(sec_ts_is_matched_device_with_display_index);

bool is_folded(struct sec_ts_fold *fold)
{
	if (IS_NOT_FOLD_DEV(fold))
		return false;

	return fold->flip_status_current == FOLD_STATUS_FOLDING;
}
EXPORT_SYMBOL(is_folded);

const char *get_name_of_fold(struct sec_ts_fold *fold)
{
	if (IS_NOT_FOLD_DEV(fold))
		return FOLD_NAME_NONE;

	return fold->name;
}
EXPORT_SYMBOL(get_name_of_fold);

int get_id_of_fold(struct sec_ts_fold *fold)
{
	if (!fold)
		return FOLD_ID_NONE;

	return fold->id;
}
EXPORT_SYMBOL(get_id_of_fold);

int get_id_of_platform(struct sec_ts_plat_data *pdata)
{
	if (!pdata)
		return FOLD_ID_NONE;

	return get_id_of_fold(pdata->fold);
}
EXPORT_SYMBOL(get_id_of_platform);

int get_id_of_dev(struct device *dev)
{
	struct sec_ts_plat_data *pdata;

	if (!dev)
		return FOLD_ID_NONE;

	pdata = dev->platform_data;
	return get_id_of_platform(pdata);
}
EXPORT_SYMBOL(get_id_of_dev);

void sec_ts_fold_ready(struct sec_ts_fold *fold)
{
	if (IS_NOT_FOLD_DEV(fold))
		return;

	fold->device_ready = true;

	if (fold->change_flip_status) {
		input_info(true, fold->dev, "%s: re-try switching\n", __func__);
		schedule_work(&fold->switching_work.work);
	}
}
EXPORT_SYMBOL(sec_ts_fold_ready);

void sec_ts_get_fold_debug_info(struct sec_ts_fold *fold, char *buf, ssize_t size)
{
	char buff[FOLD_DEBUG_INFO_SIZE] = { 0 };

	if (IS_NOT_FOLD_DEV(fold))
		return;

	snprintf(buff, sizeof(buff), "Fold Device Info(%s)\n", fold->name);
	strlcat(buf, buff, size);
	snprintf(buff, sizeof(buff), "- status:%d / current:%d\n", fold->flip_status, fold->flip_status_current);
	strlcat(buf, buff, size);
	snprintf(buff, sizeof(buff), "- flip_mismatch_count:%d\n", fold->flip_mismatch_count);
	strlcat(buf, buff, size);
}
EXPORT_SYMBOL(sec_ts_get_fold_debug_info);

static void check_fold_status(struct sec_ts_fold *fold, bool flip_changed)
{
	struct sec_ts_plat_data *plat_data;
	void *data;

	if (IS_NOT_FOLD_DEV(fold) || !fold->dev)
		return;

	data = dev_get_drvdata(fold->dev);
	if (!data) {
		input_err(true, fold->dev, "%s: no drvdata\n", __func__);
		return;
	}

	plat_data = fold->dev->platform_data;
	if (!plat_data) {
		input_err(true, fold->dev, "%s: no platform data\n", __func__);
		return;
	}

	if (!plat_data->stop_device || !plat_data->start_device || !plat_data->lpmode) {
		input_err(true, fold->dev, "%s: func pointer is not connected for platform data\n", __func__);
		return;
	}

	input_info(true, fold->dev, "%s: [%s] %s%sfolding\n", __func__, fold->name,
			flip_changed ? "changed to " : "",
			(fold->flip_status_current == FOLD_STATUS_FOLDING) ? "" : "un");

	if (plat_data->prox_power_off) {
		plat_data->prox_power_off = 0;
		input_info(true, fold->dev, "%s: clear prox_power_off\n", __func__);
	}

	switch (fold->id) {
	case FOLD_ID_MAIN:
		if (flip_changed) {
			if (fold->flip_status_current == FOLD_STATUS_FOLDING) {
				if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)) {
					if (plat_data->support_touchscreen_lid_switch) {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => LP : LID support device\n",
							__func__, fold->name);
					} else {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => IC OFF\n",
								__func__, fold->name);
						plat_data->stop_device(data);
					}
				}
			}
		} else {
			fold->flip_mismatch_count++;
			if (fold->flip_status_current == FOLD_STATUS_UNFOLDING) {
				if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF) && plat_data->mode.type.lowpower) {
					input_info(true, fold->dev, "%s: [%s] TSP IC OFF => LP mode[0x%X]\n",
							__func__, fold->name, plat_data->mode.type.lowpower);
					plat_data->start_device(data);
					plat_data->lpmode(data, TO_LOWPOWER_MODE);
				} else if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)
						&& (plat_data->mode.type.lowpower == 0)) {
					if (plat_data->support_touchscreen_lid_switch) {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => LP : LID support device\n",
								__func__, fold->name);
					} else {
						input_info(true, fold->dev, "%s: [%s] LP mode [0x0] => TSP IC OFF\n",
								__func__, fold->name);
						plat_data->stop_device(data);
					}
				} else {
					input_info(true, fold->dev, "%s: [%s] reinit, LP[0x%X]\n",
							__func__, fold->name, plat_data->mode.type.lowpower);
					if (plat_data->init)
						plat_data->init(data);
					else
						input_err(true, fold->dev, "%s: [%s] no init function. do nothing\n",
								__func__, fold->name);
				}
			}
		}
		break;
	case FOLD_ID_SUB:
		if (flip_changed) {
			if (fold->flip_status_current == FOLD_STATUS_FOLDING) {
				if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF) && plat_data->mode.type.lowpower) {
					input_info(true, fold->dev, "%s: [%s] TSP IC OFF => LP[0x%X]\n",
							__func__, fold->name, plat_data->mode.type.lowpower);
					plat_data->start_device(data);
					plat_data->lpmode(data, TO_LOWPOWER_MODE);
				}
			} else {
				if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)) {
					if (sec_ts_need_fold_off(fold)) {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => IC OFF\n",
								__func__, fold->name);
						plat_data->stop_device(data);
					} else {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => on going\n",
								__func__, fold->name);
					}
				} else if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF)) {
					if (!sec_ts_need_fold_off(fold)) {
						input_info(true, fold->dev, "%s: [%s] TSP IC OFF => LP[0x%X]\n",
								__func__, fold->name, plat_data->mode.type.lowpower);
						plat_data->start_device(data);
						plat_data->lpmode(data, TO_LOWPOWER_MODE);
					}
				}
			}
		} else {
			fold->flip_mismatch_count++;
			if (fold->flip_status_current == FOLD_STATUS_FOLDING) {
				if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF) && plat_data->mode.type.lowpower) {
					input_info(true, fold->dev, "%s: [%s] TSP IC OFF => LP[0x%X]\n",
							__func__, fold->name, plat_data->mode.type.lowpower);
					plat_data->start_device(data);
					plat_data->lpmode(data, TO_LOWPOWER_MODE);
				} else if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)
						&& plat_data->mode.type.lowpower == 0) {
					input_info(true, fold->dev, "%s: [%s] LP mode [0x0] => IC OFF\n",
							__func__, fold->name);
					plat_data->stop_device(data);
				} else if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)
						&& plat_data->mode.type.lowpower) {
					/*
					 * CAUTION!
					 * need to check there is no problem with duplicated call of lpmode function
					 */
					input_info(true, fold->dev, "%s: [%s] call LP mode again\n",
							__func__, fold->name);
					plat_data->lpmode(data, TO_LOWPOWER_MODE);
				}
			} else {
				if (sec_input_cmp_ic_status(plat_data, CHECK_LPMODE)) {
					if (sec_ts_need_fold_off(fold)) {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => IC OFF\n",
								__func__, fold->name);
						plat_data->stop_device(data);
					} else {
						input_info(true, fold->dev, "%s: [%s] TSP IC LP => on going\n",
								__func__, fold->name);
					}
				} else if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF)) {
					if (!sec_ts_need_fold_off(fold)) {
						input_info(true, fold->dev, "%s: [%s] TSP IC OFF => LP[0x%X]\n",
								__func__, fold->name, plat_data->mode.type.lowpower);
						plat_data->start_device(data);
						plat_data->lpmode(data, TO_LOWPOWER_MODE);
					}
				}
			}

		}
		break;
	default:
		break;
	}
}

static void switching_work_func(struct work_struct *work)
{
	struct sec_ts_fold *fold = container_of(work, struct sec_ts_fold,
				switching_work.work);
	struct sec_ts_plat_data *plat_data;
	bool flip_changed = false;

	if (fold == NULL) {
		input_err(true, NULL, "%s: fold data is null\n", __func__);
		return;
	}

	if (IS_NOT_FOLD_DEV(fold) || !fold->dev)
		return;

	plat_data = fold->dev->platform_data;
	if (!plat_data || !plat_data->input_dev) {
		input_err(true, fold->dev, "%s: no platform data\n", __func__);
		return;
	}

	if (mutex_lock_interruptible(&plat_data->enable_mutex)) {
		input_err(true, fold->dev, "%s: failed to lock enable_mutex\n", __func__);
		return;
	}

	if (fold->flip_status != fold->flip_status_current)
		flip_changed = true;

	if (flip_changed && !fold->device_ready) {
		input_err(true, fold->dev, "%s: device is not ready yet\n", __func__);
		fold->change_flip_status = 1;
		goto out;
	}

	fold->change_flip_status = 0;
	if (plat_data->sec_ws)
		__pm_stay_awake(plat_data->sec_ws);
	check_fold_status(fold, flip_changed);
	if (plat_data->sec_ws)
		__pm_relax(plat_data->sec_ws);
	fold->flip_status = fold->flip_status_current;
	input_info(true, fold->dev, "%s: [%s] done\n", __func__, fold->name);
out:
	mutex_unlock(&plat_data->enable_mutex);
}

void sec_ts_fold_create(struct sec_ts_plat_data *pdata)
{
	struct sec_ts_fold *fold;
	struct device *dev;
	int id;

	if (IS_ERR_OR_NULL(pdata)) {
		input_err(true, NULL, "%s: no platform data\n", __func__);
		return;
	}
	dev = pdata->dev;
	id = sec_ts_fold_parse_dt(dev);
	if (IS_NOT_FOLD(id))
		return;

	input_info(true, dev, "%s for %s\n", __func__, GET_FOLD_NAME(id));
	fold = devm_kzalloc(dev, sizeof(struct sec_ts_fold), GFP_KERNEL);
	if (!fold)
		return;

	fold->dev = dev;
	fold->id = id;
	fold->name = GET_FOLD_NAME(id);
	fold->flip_status = -1;
	if (id == FOLD_ID_SUB)
		fold->flip_status_current = FOLD_STATUS_FOLDING;
	else
		fold->flip_status_current = FOLD_STATUS_UNFOLDING;

	INIT_DELAYED_WORK(&fold->switching_work, switching_work_func);

	pdata->fold = fold;
}
EXPORT_SYMBOL(sec_ts_fold_create);

void sec_ts_fold_remove(struct sec_ts_fold *fold)
{
	if (!fold || !fold->dev)
		return;

	input_info(true, fold->dev, "%s\n", __func__);
	cancel_delayed_work_sync(&fold->switching_work);
}
EXPORT_SYMBOL(sec_ts_fold_remove);

MODULE_DESCRIPTION("Samsung touchscreen fold handler");
MODULE_LICENSE("GPL");
