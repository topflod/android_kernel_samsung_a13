/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_INPUT_LOG_H_
#define _SEC_INPUT_LOG_H_

#define SEC_INPUT_LOG_BUF_SIZE		(256 * 1024)	/* 256 KB */
#define SEC_INPUT_FAIL_HIST_BUF_SIZE	(50 * 1024)	/* 50 KB */
#if IS_ENABLED(CONFIG_SEC_INPUT_MULTI_DEVICE)
#define SEC_INPUT_RAW_DATA_BUF_SIZE	(2 * 50 * 1024)	/* 100 KB */
#else
#define SEC_INPUT_RAW_DATA_BUF_SIZE	(50 * 1024)	/* 50 KB */
#endif
#define SEC_INPUT_COMMAND_HISTORY_BUF_SIZE	(10 * 1024)	/* 10 KB */
#define SEC_INPUT_SPONGE_LOG_BUF_SIZE	(128 * 1024)	/* 128 KB */

#define SEC_INPUT_LOG_TIMESTAMP_SIZE	50
#define SEC_INPUT_LOG_EXTRA_SIZE	10

/**
 * sec_input_debug_log_msg : Leave tsp log in tsp_msg file and
 * add additional message between timestamp and tsp log.
 * ( Timestamp + additional Message + Tsp logs )
 */
void sec_input_sponge_log(char *buf);
void sec_input_debug_log_msg(char *msg, char *buf);
void sec_input_debug_fail_hist(char *msg, char *buf);
void sec_input_log_fix(void);
void sec_input_raw_data_clear(int mode);
void sec_input_debug_raw_data_msg(int mode, char *msg, char *buf);
void sec_input_debug_command_history(char *buf);
int sec_input_log_init(void);
#endif /* _SEC_INPUT_LOG_H_ */
