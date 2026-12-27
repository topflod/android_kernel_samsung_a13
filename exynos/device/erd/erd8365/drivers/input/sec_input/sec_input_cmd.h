/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_CMD_H_
#define _SEC_CMD_H_
#include <linux/atomic.h>
#include <linux/completion.h>
#include <linux/device.h>
#include <linux/kernel.h>
#include <linux/kfifo.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/workqueue.h>

#include "sec_input_mode.h"
#include "sec_ts_active_handler.h"

#define SEC_CMD(name, func, force_func, use_cases, wait_result) \
					.cmd_name = name, .cmd_func = func, .cmd_func_forced = force_func, \
					.cmd_use_cases = use_cases, .wait_read_result = wait_result
#define SEC_CMD_H(name, func, force_func, use_cases, wait_result) \
					.cmd_name = name, .cmd_func = func, .cmd_func_forced = force_func, \
					.cmd_use_cases = use_cases, .wait_read_result = wait_result, .cmd_log = 1
#define SEC_CMD_COMMON(name, cmd, vendor_func, use_cases, wait_result) \
					.cmd_name = name, .common_index = cmd, .common_vendor_func = vendor_func, \
					.cmd_use_cases = use_cases, .wait_read_result = wait_result
#define SEC_CMD_COMMON_H(name, cmd, vendor_func, use_cases, wait_result) \
					.cmd_name = name, .common_index = cmd, .common_vendor_func = vendor_func, \
					.cmd_use_cases = use_cases, .wait_read_result = wait_result, .cmd_log = 1

#define SEC_CMD_BUF_SIZE		(4096 - 1)
#define SEC_CMD_STR_LEN			256
#define SEC_CMD_RESULT_STR_LEN		(4096 - 1)
#define SEC_CMD_RESULT_STR_LEN_EXPAND	(SEC_CMD_RESULT_STR_LEN * 6)
#define SEC_CMD_PARAM_NUM		8

#define WAIT_RESULT true
#define EXIT_RESULT false

struct sec_cmd {
	struct list_head	list;
	const char		*cmd_name;
	void			(*cmd_func)(void *cmd_data);
	int			(*cmd_func_forced)(void *cmd_data);
	void			(*common_vendor_func)(void *cmd_data, enum sec_cmd_common cmd, int value); //for vendor specific
/*
 * cmd_use_cases using as below
 * 1 : call function, 0 : no call
 * first bit(1<<0) CHECK_POWEROFF
 * second bit(1<<1) CHECK_LPMODE
 * third bit(1<<2) CHECK_POWERON
 */
	int			cmd_use_cases;
	enum sec_cmd_common common_index;
	bool			wait_read_result;
	int			cmd_log;
	bool			not_support_cmds;
};

enum SEC_CMD_STATUS {
	SEC_CMD_STATUS_WAITING = 0,
	SEC_CMD_STATUS_RUNNING,		// = 1
	SEC_CMD_STATUS_OK,		// = 2
	SEC_CMD_STATUS_FAIL,		// = 3
	SEC_CMD_STATUS_EXPAND,		// = 4
	SEC_CMD_STATUS_NOT_APPLICABLE,	// = 5
};

struct sec_cmd_data {
	struct device		*vendor_dev;
	struct list_head	cmd_list_head;
	u8			cmd_state;
	char			cmd[SEC_CMD_STR_LEN];
	int			cmd_param[SEC_CMD_PARAM_NUM];
	char			*cmd_result;
	int			cmd_result_expand;
	int			cmd_result_expand_count;
	int			cmd_buffer_size;
	atomic_t			cmd_is_running;
	struct mutex		cmd_lock;
	struct mutex		fs_lock;
	struct mutex		io_lock;
	bool			wait_cmd_result_done;
	int item_count;
	char cmd_result_all[SEC_CMD_RESULT_STR_LEN];
	u8 cmd_all_factory_state;

	void (*get_fw_ver_bin)(void *cmd_data, enum sec_cmd_common cmd, int value);
	void (*get_fw_ver_ic)(void *cmd_data, enum sec_cmd_common cmd, int value);
};

void sec_cmd_set_cmd_exit(struct sec_cmd_data *data);
void sec_cmd_set_default_result(struct sec_cmd_data *data);
void sec_cmd_set_cmd_result(struct sec_cmd_data *data, char *buff);
void sec_cmd_set_cmd_result_all(struct sec_cmd_data *data, char *buff, char *item);
int sec_cmd_init(struct device *sec_dev, struct sec_cmd_data *data, struct sec_cmd *cmds,
			int len, const char *device_name);
void sec_cmd_exit(struct device *sec_dev, struct sec_cmd_data *data);
void sec_cmd_io_clear_firmware_data(struct sec_cmd_data *data);
int sec_cmd_io_init(struct sec_cmd_data *data, int type);
void sec_cmd_get_avt_info(void *device_data);
bool sec_cmd_is_running(struct sec_cmd_data *data);

#endif /* _SEC_CMD_H_ */
