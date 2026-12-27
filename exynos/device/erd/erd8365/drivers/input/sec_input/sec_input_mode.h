/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_INPUT_MODE_H_
#define _SEC_INPUT_MODE_H_

enum sec_cmd_common {
	SEC_COMMON_NONE = 0,
	SEC_COMMON_AOD,
	SEC_COMMON_AOD_RECT,
	SEC_COMMON_AOT,
	SEC_COMMON_GLOVE,
	SEC_COMMON_SPAY,
	SEC_COMMON_FOD,
	SEC_COMMON_FOD_LP,
	SEC_COMMON_FOD_RECT,
	SEC_COMMON_FOD_ICON_VISIBLE,
	SEC_COMMON_COVER,
	SEC_COMMON_WIRELESSCHARGING,
	SEC_COMMON_GRIP,
	SEC_COMMON_DEADZONE,
	SEC_COMMON_SINGLE_TAP,
	SEC_COMMON_2FINGER_TAP,
	SEC_COMMON_DEX,
	SEC_COMMON_EAR_DETECT,
	SEC_COMMON_POCKET,
	SEC_COMMON_LOW_SENSITIVITY,
	SEC_COMMON_SIP,
	SEC_COMMON_DEBUG,
	SEC_COMMON_GAME,
	SEC_COMMON_FAST_RESPONSE,
	SEC_COMMON_SNOTE,
	SEC_COMMON_FOLDING,
	SEC_COMMON_STATUS,
	SEC_COMMON_GET_X,
	SEC_COMMON_GET_Y,
	SEC_COMMON_VENDOR_NAME,
	SEC_COMMON_IC_NAME,
	SEC_COMMON_FW_VER_BIN,
	SEC_COMMON_FW_VER_IC,
	SEC_COMMON_IC_ON,
	SEC_COMMON_IC_OFF,
	SEC_COMMON_BLOCK_PALM,
	SEC_COMMON_RAWDATA_INIT,
	SEC_COMMON_RAWDATA_SIZE,
	SEC_COMMON_ALWAYS_LPM,
	SEC_COMMON_REFRESH_RATE,
	SEC_COMMON_PARTICLE_DETECTION,
	SEC_COMMON_LP_TEST,
	SEC_COMMON_WIRELESSCHARGING_FREQ,
	SEC_COMMON_FACTORY_CMD_RESULT_ALL,
	SEC_COMMON_NOT_SUPPORT,
	SEC_COMMON_MAX
};

struct sec_cmd_common_operation {
	enum sec_cmd_common cmd;
	void	(*enable)(void *device_data, void *cmd_data);
	int		(*save_value)(void *device_data);
};
void sec_common_enable(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data);
void sec_common_run(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data);
void sec_common_read(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, void *cmd_data);
int sec_common_save(enum sec_cmd_common cmd_index, char *cmd_name, void *device_data, int min, int max);

#define SEC_SAVE_FUNC(name, cmd, min_val, max_val) \
	static inline int sec_##name##_save(void *device_data) \
	{ \
		return sec_common_save(SEC_COMMON_##cmd, #name, device_data, min_val, max_val); \
	}

#define SEC_ENABLE_FUNC(name, cmd) \
	static inline void sec_##name##_enable(void *device_data, void *cmd_data) \
	{ \
		sec_common_enable(SEC_COMMON_##cmd, #name, device_data, cmd_data); \
	}

/** @brief Generate read functions for information retrieval */
#define SEC_READ_FUNC(name, cmd) \
	static inline void sec_##name(void *device_data, void *cmd_data) \
	{ \
		sec_common_read(SEC_COMMON_##cmd, #name, device_data, cmd_data); \
	}

#define SEC_RUN_FUNC(name, cmd) \
	static inline void sec_##name(void *device_data, void *cmd_data) \
	{ \
		sec_common_run(SEC_COMMON_##cmd, #name, device_data, cmd_data); \
	}

SEC_SAVE_FUNC(game, GAME, 0, 1);
SEC_SAVE_FUNC(fast_response, FAST_RESPONSE, 0, 1);
SEC_SAVE_FUNC(pocket, POCKET, 0, 1);
SEC_SAVE_FUNC(sip, SIP, 0, 1);
SEC_SAVE_FUNC(snote, SNOTE, 0, 1);
SEC_SAVE_FUNC(deadzone, DEADZONE, 0, 1);
SEC_SAVE_FUNC(single_tap, SINGLE_TAP, 0, 1);
SEC_SAVE_FUNC(aot, AOT, 0, 1);
SEC_SAVE_FUNC(aod, AOD, 0, 1);
SEC_SAVE_FUNC(spay, SPAY, 0, 1);
SEC_SAVE_FUNC(glove, GLOVE, 0, 1);
SEC_SAVE_FUNC(ear_detect, EAR_DETECT, 0, 3);
SEC_SAVE_FUNC(low_sensitivity, LOW_SENSITIVITY, 0, 3);
SEC_SAVE_FUNC(cover, COVER, 0, 3);
SEC_SAVE_FUNC(fod, FOD, 0, 1);
SEC_SAVE_FUNC(two_finger_tap, 2FINGER_TAP, 0, 1);
SEC_SAVE_FUNC(fod_icon_visible, FOD_ICON_VISIBLE, 0, 1);
SEC_SAVE_FUNC(refresh_rate, REFRESH_RATE, 0, 2);
SEC_SAVE_FUNC(particle_detection, PARTICLE_DETECTION, 0, 1);
SEC_SAVE_FUNC(lp_test, LP_TEST, 0, 1);
SEC_SAVE_FUNC(wirelesscharging_freq, WIRELESSCHARGING_FREQ, 0, U16_MAX);
int sec_aod_rect_save(void *device_data);
int sec_grip_save(void *device_data);
int sec_wirelesscharging_save(void *device_data);
int sec_fod_rect_save(void *device_data);
int sec_rawdata_save(void *device_data);
int sec_dex_save(void *device_data);

/*
 * =========================================================================
 * FEATURE ENABLE/DISABLE FUNCTIONS
 * =========================================================================
 * Functions for enabling/disabling various touch input features and modes
 */

SEC_ENABLE_FUNC(aod, AOD);
SEC_ENABLE_FUNC(aod_rect, AOD_RECT);
SEC_ENABLE_FUNC(aot, AOT);
SEC_ENABLE_FUNC(cover, COVER);
SEC_ENABLE_FUNC(glove, GLOVE);
SEC_ENABLE_FUNC(spay, SPAY);
SEC_ENABLE_FUNC(fod_rect, FOD_RECT);
SEC_ENABLE_FUNC(wireless_charging, WIRELESSCHARGING);
SEC_ENABLE_FUNC(grip, GRIP);
SEC_ENABLE_FUNC(deadzone, DEADZONE);
SEC_ENABLE_FUNC(single_tap, SINGLE_TAP);
SEC_ENABLE_FUNC(two_finger_tap, 2FINGER_TAP);
SEC_ENABLE_FUNC(dex, DEX);
SEC_ENABLE_FUNC(ear_detect, EAR_DETECT);
SEC_ENABLE_FUNC(pocket, POCKET);
SEC_ENABLE_FUNC(low_sensitivity, LOW_SENSITIVITY);
SEC_ENABLE_FUNC(sip, SIP);
SEC_ENABLE_FUNC(game, GAME);
SEC_ENABLE_FUNC(fast_response, FAST_RESPONSE);
SEC_ENABLE_FUNC(snote, SNOTE);
SEC_ENABLE_FUNC(rawdata, RAWDATA_INIT);
SEC_ENABLE_FUNC(fod_icon_visible, FOD_ICON_VISIBLE);
SEC_ENABLE_FUNC(refresh_rate, REFRESH_RATE);
SEC_ENABLE_FUNC(particle_detection, PARTICLE_DETECTION);
SEC_ENABLE_FUNC(lp_test, LP_TEST);
SEC_ENABLE_FUNC(wirelesscharging_freq, WIRELESSCHARGING_FREQ);

/*
 * =========================================================================
 * INFORMATION READ FUNCTIONS
 * =========================================================================
 * Functions for retrieving device information, status, and configuration data
 */

SEC_READ_FUNC(get_status, STATUS);
SEC_READ_FUNC(get_x, GET_X);
SEC_READ_FUNC(get_y, GET_Y);
SEC_READ_FUNC(get_vendor_name, VENDOR_NAME);
SEC_READ_FUNC(get_ic_name, IC_NAME);
SEC_READ_FUNC(get_fw_version_bin, FW_VER_BIN);
SEC_READ_FUNC(get_fw_version_ic, FW_VER_IC);
SEC_READ_FUNC(get_rawdata_size, RAWDATA_SIZE);

/*
 * =========================================================================
 * COMMAND EXECUTION FUNCTIONS
 * =========================================================================
 * Functions for executing immediate commands without changing persistent state
 */

SEC_RUN_FUNC(block_palm_event, BLOCK_PALM);
SEC_RUN_FUNC(ic_on, IC_ON);
SEC_RUN_FUNC(ic_off, IC_OFF);
SEC_RUN_FUNC(debug, DEBUG);
SEC_RUN_FUNC(fod_lowpower, FOD_LP);
SEC_RUN_FUNC(always_lpm, ALWAYS_LPM);

/*
 * =========================================================================
 * SPECIAL FUNCTIONS
 * =========================================================================
 * Functions that require custom implementation and don't fit standard patterns
 */

void sec_folding_change(void *device_data, void *cmd_data);
void sec_fod_enable(void *device_data, void *cmd_data);
void sec_factory_cmd_result_all(void *device_data, void *cmd_data);

/*
 * =========================================================================
 * COMMAND OPERATION TABLE
 * =========================================================================
 * Maps command enums to their corresponding enable and save function pointers
 * This table provides a unified interface for command dispatch and execution
 */

static struct sec_cmd_common_operation sec_cmd_common_op[SEC_COMMON_MAX + 1] = {
	{SEC_COMMON_NONE, NULL, NULL},
	{SEC_COMMON_AOD, sec_aod_enable, sec_aod_save},
	{SEC_COMMON_AOD_RECT, sec_aod_rect_enable, sec_aod_rect_save},
	{SEC_COMMON_AOT, sec_aot_enable, sec_aot_save},
	{SEC_COMMON_GLOVE, sec_glove_enable, sec_glove_save},
	{SEC_COMMON_SPAY, sec_spay_enable, sec_spay_save},
	{SEC_COMMON_FOD, sec_fod_enable, sec_fod_save},
	{SEC_COMMON_FOD_LP, sec_fod_lowpower, NULL},
	{SEC_COMMON_FOD_RECT, sec_fod_rect_enable, sec_fod_rect_save},
	{SEC_COMMON_FOD_ICON_VISIBLE, sec_fod_icon_visible_enable, sec_fod_icon_visible_save},
	{SEC_COMMON_COVER, sec_cover_enable, sec_cover_save},
	{SEC_COMMON_WIRELESSCHARGING, sec_wireless_charging_enable, sec_wirelesscharging_save},
	{SEC_COMMON_GRIP, sec_grip_enable, sec_grip_save},
	{SEC_COMMON_DEADZONE, sec_deadzone_enable, sec_deadzone_save},
	{SEC_COMMON_SINGLE_TAP, sec_single_tap_enable, sec_single_tap_save},
	{SEC_COMMON_2FINGER_TAP, sec_two_finger_tap_enable, sec_two_finger_tap_save},
	{SEC_COMMON_DEX, sec_dex_enable, sec_dex_save},
	{SEC_COMMON_EAR_DETECT, sec_ear_detect_enable, sec_ear_detect_save},
	{SEC_COMMON_POCKET, sec_pocket_enable, sec_pocket_save},
	{SEC_COMMON_LOW_SENSITIVITY, sec_low_sensitivity_enable, sec_low_sensitivity_save},
	{SEC_COMMON_SIP, sec_sip_enable, sec_sip_save},
	{SEC_COMMON_DEBUG, sec_debug, NULL},
	{SEC_COMMON_GAME, sec_game_enable, sec_game_save},
	{SEC_COMMON_FAST_RESPONSE, sec_fast_response_enable, sec_fast_response_save},
	{SEC_COMMON_SNOTE, sec_snote_enable, sec_snote_save},
	{SEC_COMMON_FOLDING, sec_folding_change, NULL},
	{SEC_COMMON_STATUS, sec_get_status, NULL},
	{SEC_COMMON_GET_X, sec_get_x, NULL},
	{SEC_COMMON_GET_Y, sec_get_y, NULL},
	{SEC_COMMON_VENDOR_NAME, sec_get_vendor_name, NULL},
	{SEC_COMMON_IC_NAME, sec_get_ic_name, NULL},
	{SEC_COMMON_FW_VER_BIN, sec_get_fw_version_bin, NULL},
	{SEC_COMMON_FW_VER_IC, sec_get_fw_version_ic, NULL},
	{SEC_COMMON_IC_ON, sec_ic_on, NULL},
	{SEC_COMMON_IC_OFF, sec_ic_off, NULL},
	{SEC_COMMON_BLOCK_PALM, sec_block_palm_event, NULL},
	{SEC_COMMON_RAWDATA_INIT, sec_rawdata_enable, sec_rawdata_save},
	{SEC_COMMON_RAWDATA_SIZE, sec_get_rawdata_size, NULL},
	{SEC_COMMON_ALWAYS_LPM, sec_always_lpm, NULL},
	{SEC_COMMON_REFRESH_RATE, sec_refresh_rate_enable, sec_refresh_rate_save},
	{SEC_COMMON_PARTICLE_DETECTION, sec_particle_detection_enable, sec_particle_detection_save},
	{SEC_COMMON_LP_TEST, sec_lp_test_enable, sec_lp_test_save},
	{SEC_COMMON_WIRELESSCHARGING_FREQ, sec_wirelesscharging_freq_enable, sec_wirelesscharging_freq_save},
	{SEC_COMMON_FACTORY_CMD_RESULT_ALL, sec_factory_cmd_result_all, NULL},
	{SEC_COMMON_MAX, NULL, NULL},
};

#endif /* _SEC_MODE_H_ */
