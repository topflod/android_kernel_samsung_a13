// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2014 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include <linux/sched/clock.h>

#include "sec_input_common.h"

void sec_input_send_uevent(struct device *sec_dev, char *test, char *result)
{
	char *event[5];
	char timestamp[32];
	char feature[32];
	char stest[32];
	char sresult[256];
	ktime_t calltime;
	u64 realtime;
	int curr_time;
	char *eol = "\0";

	SEC_NULL_RETURN(sec_dev);

	calltime = ktime_get();
	realtime = ktime_to_ns(calltime);
	do_div(realtime, NSEC_PER_USEC);
	curr_time = realtime / USEC_PER_MSEC;

	snprintf(timestamp, 32, "TIMESTAMP=%d", curr_time);
	strncat(timestamp, eol, 1);
	snprintf(feature, 32, "FEATURE=TSP");
	strncat(feature, eol, 1);
	if (!test)
		snprintf(stest, 32, "TEST=NULL");
	else
		snprintf(stest, 32, "%s", test);

	strncat(stest, eol, 1);

	if (!result)
		snprintf(sresult, 256, "RESULT=NULL");
	else
		snprintf(sresult, 256, "%s", result);

	strncat(sresult, eol, 1);

	input_info(true, sec_dev, "%s: time:%s, feature:%s, test:%s, result:%s\n",
			__func__, timestamp, feature, stest, sresult);

	event[0] = timestamp;
	event[1] = feature;
	event[2] = stest;
	event[3] = sresult;
	event[4] = NULL;

	kobject_uevent_env(&sec_dev->kobj, KOBJ_CHANGE, event);
}
EXPORT_SYMBOL(sec_input_send_uevent);

void sec_input_send_probed_uevent(struct device *sec_dev)
{
	char result[32];

	SEC_NULL_RETURN(sec_dev);
	snprintf(result, sizeof(result), "RESULT=PROBE_DONE");
	sec_input_send_uevent(sec_dev, NULL, result);
}
EXPORT_SYMBOL(sec_input_send_probed_uevent);

void sec_input_result_pass_uevent(struct sec_ts_plat_data *pdata, char *test)
{
	char result[16];

	SEC_NULL_RETURN(pdata);
	snprintf(result, sizeof(result), "RESULT=PASS");
	sec_input_send_uevent(pdata->sec_dev, test, result);
}
EXPORT_SYMBOL(sec_input_result_pass_uevent);

void sec_input_result_i2c_uevent(struct sec_ts_plat_data *pdata, char *test)
{
	char result[16];

	SEC_NULL_RETURN(pdata);

	snprintf(result, sizeof(result), "RESULT=I2C");
	sec_input_send_uevent(pdata->sec_dev, test, result);
}
EXPORT_SYMBOL(sec_input_result_i2c_uevent);

void sec_input_result_reset_uevent(struct sec_ts_plat_data *pdata, char *test)
{
	char result[16];

	SEC_NULL_RETURN(pdata);

	snprintf(result, sizeof(result), "RESULT=RESET");
	sec_input_send_uevent(pdata->sec_dev, test, result);
}
EXPORT_SYMBOL(sec_input_result_reset_uevent);

void sec_input_result_fail_uevent(struct sec_ts_plat_data *pdata, char *test)
{
	char result[16];

	SEC_NULL_RETURN(pdata);

	snprintf(result, sizeof(result), "RESULT=FAIL");
	sec_input_send_uevent(pdata->sec_dev, test, result);
}
EXPORT_SYMBOL(sec_input_result_fail_uevent);

void sec_input_send_status_uevent(struct sec_ts_plat_data *pdata, SEC_INPUT_UEVENT_STATUS type, int value)
{
	char test[32] = { 0 };
	char result[32] = { 0 };

	SEC_NULL_RETURN(pdata);

	switch (type) {
	case STATUS_TYPE_WET:
		snprintf(test, sizeof(test), "STATUS=WET");
		break;
	case STATUS_TYPE_NOISE:
		snprintf(test, sizeof(test), "STATUS=NOISE");
		break;
	case STATUS_TYPE_FREQ:
		snprintf(test, sizeof(test), "STATUS=FREQ");
		break;
	case STATUS_TYPE_WIRELESS:
		snprintf(test, sizeof(test), "STATUS=WIRELESS");
		break;
	default:
		input_info(true, pdata->sec_dev, "%s: undefined type %d\n", __func__, type);
		return;
	}

	snprintf(result, sizeof(result), "VALUE=%d", value);
	sec_input_send_uevent(pdata->sec_dev, test, result);
}
EXPORT_SYMBOL(sec_input_send_status_uevent);

void sec_input_send_gesture_uevent(struct sec_ts_plat_data *pdata, int type, int x, int y)
{
	char buff[SEC_TS_GESTURE_REPORT_BUFF_SIZE] = { 0 };
	char test[32] = { 0 };
	char result[32] = { 0 };

	SEC_NULL_RETURN(pdata);

	snprintf(test, sizeof(test), "GESTURE=%d", type);
	snprintf(result, sizeof(result), "POS=%d,%d", x, y);

	sec_input_send_uevent(pdata->sec_dev, test, result);

	if (type == SPONGE_EVENT_TYPE_SPAY) {
		snprintf(buff, sizeof(buff), "SPAY");
		if (!IS_ERR_OR_NULL(pdata))
			pdata->hw_param.all_spay_count++;
	} else if (type == SPONGE_EVENT_TYPE_SINGLE_TAP) {
		snprintf(buff, sizeof(buff), "SINGLE TAP");
	} else if (type == SPONGE_EVENT_TYPE_AOD_DOUBLETAB) {
		snprintf(buff, sizeof(buff), "AOD");
		if (!IS_ERR_OR_NULL(pdata))
			pdata->hw_param.all_aod_tap_count++;
	} else if (type == SPONGE_EVENT_TYPE_FOD_PRESS) {
		snprintf(buff, sizeof(buff), "FOD PRESS");
	} else if (type == SPONGE_EVENT_TYPE_FOD_RELEASE) {
		snprintf(buff, sizeof(buff), "FOD RELEASE");
	} else if (type == SPONGE_EVENT_TYPE_FOD_OUT) {
		snprintf(buff, sizeof(buff), "FOD OUT");
	} else if (type == SPONGE_EVENT_TYPE_TSP_SCAN_UNBLOCK) {
		snprintf(buff, sizeof(buff), "SCAN UNBLOCK");
	} else if (type == SPONGE_EVENT_TYPE_TSP_SCAN_BLOCK) {
		snprintf(buff, sizeof(buff), "SCAN BLOCK");
	} else if (type == SPONGE_EVENT_TYPE_LONG_PRESS) {
		snprintf(buff, sizeof(buff), "LONG PRESS");
	} else if (type == SPONGE_EVENT_TYPE_PARTICLE_DETECTED) {
		snprintf(buff, sizeof(buff), "PARTICLE DETECT");
	} else if (type == SPONGE_EVENT_TYPE_LP_TEST_FINGER_RELEASE) {
		snprintf(buff, sizeof(buff), "LP RELEASE");
	} else {
		return;
	}

	input_info(true, pdata->sec_dev, "%s: %s\n", __func__, buff);
}
EXPORT_SYMBOL(sec_input_send_gesture_uevent);

void sec_input_send_taas_uevent(struct sec_ts_plat_data *pdata, SEC_INPUT_UEVENT_TAAS type)
{
	char taas[32] = { 0 };
	char result[64] = { 0 };

	SEC_NULL_RETURN(pdata);
	snprintf(taas, sizeof(taas), "TAAS=CASB");

	switch (type) {
	case TAAS_STM_FORCE_CAL:
		snprintf(result, sizeof(result), "RESULT=STM TSP Force Calibration Event");
		break;
	default:
		input_info(true, pdata->sec_dev, "%s: undefined type %d\n", __func__, type);
		return;
	}
	sec_input_send_uevent(pdata->sec_dev, taas, result);
}
EXPORT_SYMBOL(sec_input_send_taas_uevent);

void sec_input_send_cover_uevent(struct sec_ts_plat_data *pdata, int status)
{
	char result[32];

	SEC_NULL_RETURN(pdata);
	snprintf(result, sizeof(result), "COVER=%d", status);
	sec_input_send_uevent(pdata->sec_dev, NULL, result);
}
EXPORT_SYMBOL(sec_input_send_cover_uevent);

MODULE_DESCRIPTION("Samsung Input Device UEvent");
MODULE_LICENSE("GPL");
