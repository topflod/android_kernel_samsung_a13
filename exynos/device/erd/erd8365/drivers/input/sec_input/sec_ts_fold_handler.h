/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_ts_fold_handler.h
 *
 * Core file for Samsung input device driver for fold device
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _SEC_TS_FOLD_HANDLER_H_
#define _SEC_TS_FOLD_HANDLER_H_


#include <linux/device.h>
#include <linux/workqueue.h>

#define FOLD_DEBUG_INFO_SIZE	256

#define FOLD_ID_NONE			0
#define FOLD_ID_MAIN			1
#define FOLD_ID_SUB			2
#define FOLD_NAME_NONE			"NONE"
#define FOLD_STATUS_FOLDING		1
#define FOLD_STATUS_UNFOLDING		0
#define GET_FOLD_ID(fold)		get_id_of_fold(fold)
#define IS_FOLD(id)			(id == FOLD_ID_MAIN || id == FOLD_ID_SUB)
#define IS_FOLD_DEV(fold)		IS_FOLD(GET_FOLD_ID(fold))
#define IS_NOT_FOLD(id)			!IS_FOLD(id)
#define IS_NOT_FOLD_DEV(fold)		IS_NOT_FOLD(GET_FOLD_ID(fold))
#define GET_FOLD_NAME(id)		(id == FOLD_ID_MAIN ? "MAIN" : id == FOLD_ID_SUB ? "SUB" : FOLD_NAME_NONE)
#define GET_SEC_CLASS_DEVT_TSP(fold)	(GET_FOLD_ID(fold) == FOLD_ID_MAIN ? SEC_CLASS_DEVT_TSP1 \
						: GET_FOLD_ID(fold) == FOLD_ID_SUB ? SEC_CLASS_DEVT_TSP2 \
						: SEC_CLASS_DEVT_TSP)
#if IS_ENABLED(CONFIG_SEC_ABC)
#define GET_INT_ABC_TYPE(fold)		(GET_FOLD_ID(fold) == FOLD_ID_SUB ? SEC_ABC_SEND_EVENT_TYPE_SUB \
						: SEC_ABC_SEND_EVENT_TYPE)
#endif

struct sec_ts_fold;
struct sec_ts_plat_data;

#if IS_ENABLED(CONFIG_SEC_INPUT_MULTI_DEVICE)
bool sec_ts_need_fold_off(struct sec_ts_fold *fold);
void sec_ts_set_fold_state(struct sec_ts_fold *fold, int state);
void sec_ts_refresh_fold_state(struct sec_ts_fold *fold);
bool sec_ts_is_matched_device_with_display_index(struct sec_ts_fold *fold, int display_index);
bool is_folded(struct sec_ts_fold *fold);
const char *get_name_of_fold(struct sec_ts_fold *fold);
int get_id_of_fold(struct sec_ts_fold *fold);
int get_id_of_platform(struct sec_ts_plat_data *pdata);
int get_id_of_dev(struct device *dev);
void sec_ts_fold_ready(struct sec_ts_fold *fold);

void sec_ts_fold_create(struct sec_ts_plat_data *pdata);
void sec_ts_fold_remove(struct sec_ts_fold *fold);
void sec_ts_get_fold_debug_info(struct sec_ts_fold *fold,
		char *buf, ssize_t size);
#else
static inline bool sec_ts_need_fold_off(struct sec_ts_fold *fold) { return false; }
static inline void sec_ts_set_fold_state(struct sec_ts_fold *fold, int state) {}
static inline void sec_ts_refresh_fold_state(struct sec_ts_fold *fold) {}
static inline bool sec_ts_is_matched_device_with_display_index(struct sec_ts_fold *fold, int display_index) { return true; }
static inline bool is_folded(struct sec_ts_fold *fold) { return false; }
static inline const char *get_name_of_fold(struct sec_ts_fold *fold) { return FOLD_NAME_NONE; }
static inline int get_id_of_fold(struct sec_ts_fold *fold) { return FOLD_ID_NONE; }
static inline int get_id_of_platform(struct sec_ts_plat_data *pdata) { return FOLD_ID_NONE; }
static inline int get_id_of_dev(struct device *dev) { return FOLD_ID_NONE; }
static inline void sec_ts_fold_ready(struct sec_ts_fold *fold) {}

static inline void sec_ts_fold_create(struct sec_ts_plat_data *pdata) {}
static inline void sec_ts_fold_remove(struct sec_ts_fold *fold) {}
static inline void sec_ts_get_fold_debug_info(struct sec_ts_fold *fold,
		char *buf, ssize_t size) { return; }
#endif
#endif /* _SEC_TS_FOLD_HANDLER_H_ */
