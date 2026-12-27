// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "sec_ts_active_handler.h"
#include "sec_input_common.h"
#include "sec_ts_fold_handler.h"

static int folding_state = -1;
static struct sec_ts_plat_data *pdata_active = NULL;
static struct sec_ts_plat_data *pdata_main = NULL;
static struct sec_ts_plat_data *pdata_sub = NULL;

void sec_ts_active_handler_init(int device_id, struct sec_ts_plat_data *pdata)
{
	if (IS_ERR_OR_NULL(pdata))
		return;
	if (device_id == FOLD_ID_SUB) {
		if (pdata_sub)
			input_info(true, pdata_sub->dev, "%s: already assigned sub!\n", __func__);
		pdata_sub = pdata;
		input_info(true, pdata_sub->dev, "%s: sub\n", __func__);
	} else {
		if (pdata_main)
			input_info(true, pdata_main->dev, "%s: already assigned main!\n", __func__);
		pdata_main = pdata;
		pdata_active = pdata;
		input_info(true, pdata_main->dev, "%s: main\n", __func__);
	}
}
EXPORT_SYMBOL(sec_ts_active_handler_init);

struct device *sec_ts_active_get_dev(void)
{
	if (IS_ERR_OR_NULL(pdata_active))
		return NULL;
	return pdata_active->dev;
}
EXPORT_SYMBOL(sec_ts_active_get_dev);

void *sec_ts_active_get(void)
{
	return pdata_active;
}

void sec_ts_active_set_folding(int state)
{
	folding_state = state;
}

void *sec_ts_active_switch_device(void)
{
	if (folding_state != -1) {
		if (folding_state == FOLD_STATUS_FOLDING)
			pdata_active = pdata_sub;
		else
			pdata_active = pdata_main;
	}

	if (IS_ERR_OR_NULL(pdata_active))
		return NULL;
	input_info(true, pdata_active->dev, "%s : is_folded(%d)\n", __func__, is_folded(pdata_active->fold));
	return pdata_active;
}

MODULE_DESCRIPTION("Samsung TouchScreen Active Device Handler");
MODULE_LICENSE("GPL");
