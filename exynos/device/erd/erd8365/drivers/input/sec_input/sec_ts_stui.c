// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "sec_input_common.h"
#include "sec_ts_fold_handler.h"
#include "sec_ts_active_handler.h"

struct sec_ts_secure_data {
	int (*stui_tsp_enter)(void);
	int (*stui_tsp_exit)(void);
	int (*stui_tsp_type)(void);
};
static struct sec_ts_secure_data *psecuretsp = NULL;


void stui_tsp_init(int (*stui_tsp_enter)(void), int (*stui_tsp_exit)(void), int (*stui_tsp_type)(void))
{
	pr_info("%s %s: called\n", SECLOG, __func__);

	psecuretsp = kzalloc(sizeof(struct sec_ts_secure_data), GFP_KERNEL);

	if (psecuretsp != NULL) {
		psecuretsp->stui_tsp_enter = stui_tsp_enter;
		psecuretsp->stui_tsp_exit = stui_tsp_exit;
		psecuretsp->stui_tsp_type = stui_tsp_type;
	}
}
EXPORT_SYMBOL(stui_tsp_init);


int stui_tsp_enter(void)
{
	struct sec_ts_plat_data *pdata = NULL;

	if (psecuretsp != NULL) {
		pr_info("%s %s: psecuretsp->stui_tsp_enter called!\n", SECLOG, __func__);
		return psecuretsp->stui_tsp_enter();
	}

	pdata = sec_ts_active_get();
	if (IS_ERR_OR_NULL(pdata) || IS_ERR_OR_NULL(pdata->stui_tsp_enter))
		return  -EINVAL;
	pr_info("%s %s: pdata->stui_tsp_enter called!\n", SECLOG, __func__);
	return pdata->stui_tsp_enter();
}
EXPORT_SYMBOL(stui_tsp_enter);

int stui_tsp_exit(void)
{
	struct sec_ts_plat_data *pdata = NULL;

	if (psecuretsp != NULL) {
		pr_info("%s %s: psecuretsp->stui_tsp_exit called!\n", SECLOG, __func__);
		return psecuretsp->stui_tsp_exit();
	}

	pdata = sec_ts_active_get();
	if (IS_ERR_OR_NULL(pdata) || IS_ERR_OR_NULL(pdata->stui_tsp_exit))
		return  -EINVAL;
	pr_info("%s %s: pdata->stui_tsp_exit called!\n", SECLOG, __func__);
	return pdata->stui_tsp_exit();
}
EXPORT_SYMBOL(stui_tsp_exit);

int stui_tsp_type(void)
{
	struct sec_ts_plat_data *pdata = NULL;

	if (psecuretsp != NULL) {
		pr_info("%s %s: psecuretsp->stui_tsp_type called!\n", SECLOG, __func__);
		return psecuretsp->stui_tsp_type();
	}

	pdata = sec_ts_active_switch_device();
	if (IS_ERR_OR_NULL(pdata) || IS_ERR_OR_NULL(pdata->stui_tsp_type))
		return  -EINVAL;

	pr_info("%s %s: pdata->stui_tsp_type called!\n", SECLOG, __func__);
	return pdata->stui_tsp_type();
}
EXPORT_SYMBOL(stui_tsp_type);

MODULE_DESCRIPTION("Samsung input common secure");
MODULE_LICENSE("GPL");