/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_input.h
 *
 * Core file for Samsung input device driver
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_TS_DATA_H_
#define _SEC_TS_DATA_H_

#include <linux/device.h>
#include <linux/input.h>
#include <linux/version.h>

#define SECURE_TOUCH_ENABLE		1
#define SECURE_TOUCH_DISABLE	0

#if (KERNEL_VERSION(5, 6, 0) <= LINUX_VERSION_CODE)
#define sec_input_proc_ops(ops_owner, ops_name, read_fn, write_fn)\
const struct proc_ops ops_name = {\
	.proc_read = read_fn,\
	.proc_write = write_fn,\
	.proc_lseek = generic_file_llseek,\
}
#else
#define sec_input_proc_ops(ops_owner, ops_name, read_fn, write_fn)\
const struct file_operations ops_name = {\
	.owner = ops_owner,\
	.read = read_fn,\
	.write = write_fn,\
	.llseek = generic_file_llseek,\
}
#endif

/*
 * sys/class/sec/tsp/support_feature
 * bit value should be made a promise with InputFramework.
 */
#define INPUT_FEATURE_ENABLE_SETTINGS_AOT			(1 << 0) /* Double tap wakeup settings */
#define INPUT_FEATURE_ENABLE_PRESSURE				(1 << 1) /* homekey pressure */
//#define INPUT_FEATURE_ENABLE_SYNC_RR120(1 << 2) /* UNUSED: sync reportrate 120hz */
#define INPUT_FEATURE_ENABLE_VRR					(1 << 3) /* variable refresh rate (support 240hz) */
#define INPUT_FEATURE_SUPPORT_WIRELESS_TX			(1 << 4) /* enable call wireless cmd during wireless power sharing */
#define INPUT_FEATURE_ENABLE_SYSINPUT_ENABLED		(1 << 5) /* resume/suspend called by system input service */
#define INPUT_FEATURE_ENABLE_PROX_LP_SCAN_ENABLED	(1 << 6) /* prox_lp_scan_mode called by system input service */

#define INPUT_FEATURE_SUPPORT_OPEN_SHORT_TEST		(1 << 8) /* open/short test support */
#define INPUT_FEATURE_SUPPORT_MIS_CALIBRATION_TEST	(1 << 9) /* mis-calibration test support */
#define INPUT_FEATURE_ENABLE_MULTI_CALIBRATION		(1 << 10) /* multi calibration support */

#define INPUT_FEATURE_SUPPORT_PARTICLE_DETECT			(1 << 11) /* detecting particle on the folded panel */

#define INPUT_FEATURE_SUPPORT_INPUT_MONITOR			(1 << 16) /* input monitor support */

#define INPUT_FEATURE_SUPPORT_RAWDATA_TRANSFER		(1 << 18) /* rawdata motion control */
#define INPUT_FEATURE_SUPPORT_POCKET_DETECT			(1 << 19) /* rawdata motion control: pocket */
#define INPUT_FEATURE_SUPPORT_MOTION_PALM			(1 << 20) /* rawdata motion control: palm */
#define INPUT_FEATURE_SUPPORT_MOTION_AIVF			(1 << 21) /* rawdata motion control: aivf */
#define INPUT_FEATURE_SUPPORT_MOTION_PALM_SWIPE		(1 << 22) /* rawdata motion control: palm swipe */
#define INPUT_FEATURE_SUPPORT_MOTION_AWD			(1 << 23) /* rawdata motion control: awd */

#define BTN_PALM				0x118	/* palm flag */
#define BTN_LARGE_PALM			0x119	/* large palm flag */

#define ABS_MT_CUSTOM			0x3e	/* custom event */

enum grip_write_mode {
	G_NONE			= 0,
	G_SET_EDGE_HANDLER	= 1,
	G_SET_EDGE_ZONE		= 2,
	G_SET_NORMAL_MODE	= 4,
	G_SET_LANDSCAPE_MODE	= 8,
	G_CLR_LANDSCAPE_MODE	= 16,
};

enum grip_set_data {
	ONLY_EDGE_HANDLER	= 0,
	GRIP_ALL_DATA		= 1,
};

enum external_noise_mode {
	EXT_NOISE_MODE_NONE	= 0,
	EXT_NOISE_MODE_MONITOR	= 1,	/* for dex mode */
	EXT_NOISE_MODE_MAX,		/* add new mode above this line */
};
/*
enum wireless_charger_param {
	TYPE_WIRELESS_CHARGER_NONE	= 0,
	TYPE_WIRELESS_CHARGER		= 1,
	TYPE_WIRELESS_BATTERY_PACK	= 3,
};
*/
enum charger_param {
	TYPE_WIRE_CHARGER_NONE	= 0,
	TYPE_WIRE_CHARGER		= 1,
};

enum set_temperature_state {
	SEC_INPUT_SET_TEMPERATURE_NORMAL	= 0,
	SEC_INPUT_SET_TEMPERATURE_IN_IRQ,
	SEC_INPUT_SET_TEMPERATURE_FORCE,
};

/* FACTORY TEST RESULT SAVING FUNCTION
 * bit 3 ~ 0 : OCTA Assy
 * bit 7 ~ 4 : OCTA module
 * param[0] : OCTA modue(1) / OCTA Assy(2)
 * param[1] : TEST NONE(0) / TEST FAIL(1) / TEST PASS(2) : 2 bit
 */
#define TEST_OCTA_MODULE 1
#define TEST_OCTA_ASSAY  2
#define TEST_OCTA_NONE  0
#define TEST_OCTA_FAIL  1
#define TEST_OCTA_PASS  2

/*
 * write 0xE4 [ 11 | 10 | 01 | 00 ]
 * MSB <-------------------> LSB
 * read 0xE4
 * mapping sequnce : LSB -> MSB
 * struct sec_ts_test_result {
 * * assy : front + OCTA assay
 * * module : only OCTA
 *  union {
 *   struct {
 *u8 assy_count:2;  -> 00
 *u8 assy_result:2;  -> 01
 *u8 module_count:2; -> 10
 *u8 module_result:2; -> 11
 *   } __packed;
 *   unsigned char data[1];
 *  };
 *};
 */

struct sec_ts_test_result {
	union {
		struct {
			u8 assy_count:2;
			u8 assy_result:2;
			u8 module_count:2;
			u8 module_result:2;
		} __packed;
		unsigned char data[1];
	};
};

enum sponge_event_type {
	SPONGE_EVENT_TYPE_SPAY				= 0x04,
	SPONGE_EVENT_TYPE_SINGLE_TAP			= 0x08,
	SPONGE_EVENT_TYPE_AOD_PRESS			= 0x09,
	SPONGE_EVENT_TYPE_AOD_LONGPRESS		= 0x0A,
	SPONGE_EVENT_TYPE_AOD_DOUBLETAB		= 0x0B,
	SPONGE_EVENT_TYPE_AOD_HOMEKEY_PRESS		= 0x0C,
	SPONGE_EVENT_TYPE_AOD_HOMEKEY_RELEASE		= 0x0D,
	SPONGE_EVENT_TYPE_AOD_HOMEKEY_RELEASE_NO_HAPTIC	= 0x0E,
	SPONGE_EVENT_TYPE_FOD_PRESS			= 0x0F,
	SPONGE_EVENT_TYPE_FOD_RELEASE			= 0x10,
	SPONGE_EVENT_TYPE_FOD_OUT			= 0x11,
	SPONGE_EVENT_TYPE_LONG_PRESS			= 0x12,
	SPONGE_EVENT_TYPE_LP_TEST_FINGER_RELEASE	= 0x13,
	SPONGE_EVENT_TYPE_TSP_SCAN_UNBLOCK		= 0xE1,
	SPONGE_EVENT_TYPE_TSP_SCAN_BLOCK		= 0xE2,
	SPONGE_EVENT_TYPE_PARTICLE_DETECTED		= 0xE3,
};

enum proximity_event_type {
	PROX_EVENT_TYPE_NP_FAR				= 0,
	PROX_EVENT_TYPE_NP_SENSITIVE_CLOSE		= 1,
	PROX_EVENT_TYPE_NP_ENOUGH_CLOSE		= 2,
	PROX_EVENT_TYPE_NP_STRONG_CLOSE		= 3,
	PROX_EVENT_TYPE_LP_CLOSE			= 4,
	PROX_EVENT_TYPE_LP_FAR				= 5,

	PROX_EVENT_TYPE_POCKET_RELEASE			= 10,
	PROX_EVENT_TYPE_POCKET_PRESS			= 11,

	PROX_EVENT_TYPE_LIGHTSENSOR_RELEASE		= 20,
	PROX_EVENT_TYPE_LIGHTSENSOR_PRESS		= 21,
};

/* SEC_TS_DEBUG : Print event contents */
#define SEC_TS_DEBUG_PRINT_ALLEVENT  0x01
#define SEC_TS_DEBUG_PRINT_ONEEVENT  0x02
#define SEC_TS_DEBUG_PRINT_READ_CMD  0x04
#define SEC_TS_DEBUG_PRINT_WRITE_CMD 0x08
#define SEC_TS_DEBUG_PRINT_MOVE_EVENT 0x10

#define CMD_RESULT_WORD_LEN		10

#define SEC_TS_I2C_RETRY_CNT		3
#define SEC_TS_WAIT_RETRY_CNT		100

#define SEC_TS_LOCATION_DETECT_SIZE	6
#define SEC_TS_SUPPORT_TOUCH_COUNT	10
#define SEC_TS_GESTURE_REPORT_BUFF_SIZE	20

/* SPONGE MODE 0x00 */
#define SEC_TS_MODE_SPONGE_SWIPE		(1 << 1)
#define SEC_TS_MODE_SPONGE_AOD			(1 << 2)
#define SEC_TS_MODE_SPONGE_SINGLE_TAP		(1 << 3)
#define SEC_TS_MODE_SPONGE_PRESS		(1 << 4)
#define SEC_TS_MODE_SPONGE_DOUBLETAP_TO_WAKEUP	(1 << 5)
#define SEC_TS_MODE_SPONGE_TWO_FINGER_DOUBLETAP	(1 << 7)
#define SEC_TS_MODE_SPONGE_VVC			(1 << 8)

/* SPONGE MODE 0x01 */
#define SEC_TS_MODE_SPONGE_INF_DUMP_CLEAR	(1 << 0)
#define SEC_TS_MODE_SPONGE_INF_DUMP		(1 << 1)
#define SEC_TS_MODE_SPONGE_AOD_NOTI_RECT_AOT	(1 << 2)

/* SPONGE library parameters */
#define SEC_TS_MAX_SPONGE_DUMP_BUFFER		512
#define SEC_TS_SPONGE_DUMP_EVENT_MASK		0x7F
#define SEC_TS_SPONGE_DUMP_INF_MASK		0x80
#define SEC_TS_SPONGE_DUMP_INF_SHIFT		7

/* SEC_TS SPONGE OPCODE COMMAND */
#define SEC_TS_CMD_SPONGE_FEATURE_ENABLE_0	0x00
#define SEC_TS_CMD_SPONGE_FEATURE_ENABLE_1	0x01
#define SEC_TS_CMD_SPONGE_DUMP_FLUSH		SEC_TS_CMD_SPONGE_FEATURE_ENABLE_1	/* will be removed. */
#define SEC_TS_CMD_SPONGE_AOD_RECT		0x02
#define SEC_TS_CMD_SPONGE_AOD_ACTIVE_INFO	0x0A
#define SEC_TS_CMD_SPONGE_OFFSET_UTC		0x10
#define SEC_TS_CMD_SPONGE_PRESS_PROPERTY	0x14
#define SEC_TS_CMD_SPONGE_FOD_INFO		0x15
#define SEC_TS_CMD_SPONGE_FOD_POSITION		0x19
#define SEC_TS_CMD_SPONGE_AOD_NOTI_RECT		0x53
#define SEC_TS_CMD_SPONGE_GET_INFO		0x90
#define SEC_TS_CMD_SPONGE_WRITE_PARAM		0x91
#define SEC_TS_CMD_SPONGE_READ_PARAM		0x92
#define SEC_TS_CMD_SPONGE_NOTIFY_PACKET		0x93
#define SEC_TS_CMD_SPONGE_LP_DUMP		0xF0
#define SEC_TS_CMD_SPONGE_LP_DUMP_CUR_IDX	0xF2
#define SEC_TS_CMD_SPONGE_LP_DUMP_EVENT		0xF4

#define SEC_INPUT_DEFAULT_AVDD_NAME		"tsp_avdd_ldo"
#define SEC_INPUT_DEFAULT_DVDD_NAME		"tsp_io_ldo"

#define SEC_TS_MAX_FW_PATH			64
#define TSP_EXTERNAL_FW				"tsp.bin"
#define TSP_EXTERNAL_FW_SIGNED			"tsp_signed.bin"
#define TSP_SPU_FW_SIGNED			"/TSP/ffu_tsp.bin"

#define SEC_TS_MAX_STR				256

enum fw_version_index {
	SEC_INPUT_FW_IC_VER = 0,
	SEC_INPUT_FW_VER_PROJECT_ID,
	SEC_INPUT_FW_MODULE_VER,
	SEC_INPUT_FW_VER,
	SEC_INPUT_FW_INDEX_MAX,
};

enum bringup_fw_update_condition {
	BRINGUP_NONE = 0,
	BRINGUP_SKIP_FW_UPDATE = 1,
	BRINGUP_SKIP_FW_UPDATE_WITH_REQUEST_FW = 2,
	BRINGUP_FW_UPDATE_WHEN_VERSION_MISMATCH = 3,
	BRINGUP_FW_UPDATE_ALWAYS = 5,
};

#if IS_ENABLED(CONFIG_SEC_ABC)
#define SEC_ABC_SEND_EVENT_TYPE "MODULE=tsp@WARN=tsp_int_fault"
#define SEC_ABC_SEND_EVENT_TYPE_SUB "MODULE=tsp_sub@WARN=tsp_int_fault"
#endif

/*If you want to add mode, please check "MODE_TO_CHECK_BIT" as well.*/
enum power_mode {
	SEC_INPUT_STATE_POWER_OFF = 0,
	SEC_INPUT_STATE_LPM,
	SEC_INPUT_STATE_POWER_ON
};

#define CHECK_POWEROFF		(1 << SEC_INPUT_STATE_POWER_OFF)
#define CHECK_LPMODE		(1 << SEC_INPUT_STATE_LPM)
#define CHECK_POWERON		(1 << SEC_INPUT_STATE_POWER_ON)
#define CHECK_ON_LP		(CHECK_POWERON | CHECK_LPMODE)
#define CHECK_ALL		(CHECK_POWERON | CHECK_LPMODE | CHECK_POWEROFF)
#define MODE_TO_CHECK_BIT(x)	(1 << x)


#define SEC_TS_TOUCHTYPE_NORMAL		0
#define SEC_TS_TOUCHTYPE_HOVER		1
#define SEC_TS_TOUCHTYPE_FLIPCOVER	2
#define SEC_TS_TOUCHTYPE_GLOVE		3
#define SEC_TS_TOUCHTYPE_STYLUS		4
#define SEC_TS_TOUCHTYPE_PALM		5
#define SEC_TS_TOUCHTYPE_WET		6
#define SEC_TS_TOUCHTYPE_PROXIMITY	7
#define SEC_TS_TOUCHTYPE_JIG		8

struct sec_ts_ic_mode_status {
	union {
		struct {
			u8 call:1;
			u8 pocket:1;
			u8 lowsen:1;
			u8 sip:1;
			u8 wireless:1;
			u8 ta:1;
			u8 note:1;
			u8 cover:1;
			u8 noise:1;
			u8 game:1;
			u8 glove:1;
			u8 wet:1;
			u8 reserved:4;
		} __packed;
		unsigned char data[2];
	};
};

/* 16 byte protocol /w displayG. */
struct sec_input_event_coordinate_protocol {
	u8 eid:2;
	u8 tid:4;
	u8 tchsta:2;
	u8 x_11_4;
	u8 y_11_4;
	u8 y_3_0:4;
	u8 x_3_0:4;
	u8 major;
	u8 minor;
	u8 z:6;
	u8 ttype_3_2:2;
	u8 left_event:5;
	u8 max_energy:1;
	u8 ttype_1_0:2;
	u8 noise_level;
	u8 max_strength;
	u8 hover_id_num:4;
	u8 noise_status:2;
	u8 eom:1;/* end of move */
	u8 game_mode:1;
	u8 freq_id:4;
	u8 reserved_11:4;
	u8 call:1;
	u8 pocket:1;
	u8 lowsen:1;
	u8 sip:1;
	u8 wireless:1;
	u8 ta:1;
	u8 note:1;
	u8 cover:1;
	u8 reserved_13;
	u8 reserved_14;
	u8 reserved_15;
} __packed;


struct sec_ts_ic_info {
	char vendor[16];
	char name[16];
	char prefix[3];
	bool tddi;

	int num_x;
	int num_y;
	int max_x;
	int max_y;
};

enum switch_system_mode {
	TO_TOUCH_MODE		= 0,
	TO_LOWPOWER_MODE	= 1,
};

/*
 * sec_cover_state need to match with CoverState class of frameworks
 */
enum sec_cover_type {
	SEC_COVER_TYPE_FLIP_COVER		= 0,
	SEC_COVER_TYPE_SVIEW_COVER		= 1,
	SEC_COVER_TYPE_NONE			= 2,
	SEC_COVER_TYPE_SVIEW_CHARGER_COVER	= 3,
	SEC_COVER_TYPE_HEALTH_COVER		= 4,
	SEC_COVER_TYPE_S_CHARGER_COVER		= 5,
	SEC_COVER_TYPE_S_VIEW_WALLET_COVER	= 6,
	SEC_COVER_TYPE_LED_COVER		= 7,
	SEC_COVER_TYPE_CLEAR_COVER		= 8,
	SEC_COVER_TYPE_KEYBOARD_KOR_COVER	= 9,

	SEC_COVER_TYPE_KEYBOARD_US_COVER		= 10,
	SEC_COVER_TYPE_NEON_COVER		= 11,
	SEC_COVER_TYPE_ALCANTARA_COVER		= 12,
	SEC_COVER_TYPE_GAMEPACK_COVER		= 13,
	SEC_COVER_TYPE_LED_BACK_COVER		= 14,
	SEC_COVER_TYPE_CLEAR_SIDE_VIEW_COVER	= 15,
	SEC_COVER_TYPE_MINI_SVIEW_WALLET_COVER	= 16,
	SEC_COVER_TYPE_CLEAR_CAMERA_VIEW_COVER	= 17,

	SEC_COVER_TYPE_MONTBLANC_COVER		= 100,

	SEC_COVER_TYPE_NFC_SMART_COVER		= 255,
};

#define TEST_MODE_MIN_MAX		false
#define TEST_MODE_ALL_NODE		true
#define TEST_MODE_READ_FRAME		false
#define TEST_MODE_READ_CHANNEL		true

enum offset_fac_position {
	OFFSET_FAC_NOSAVE	= 0,	/* FW index 0 */
	OFFSET_FAC_SUB		= 1,	/* FW Index 2 */
	OFFSET_FAC_MAIN		= 2,	/* FW Index 3 */
	OFFSET_FAC_SVC		= 3,	/* FW Index 4 */
};

enum offset_fw_position {
	OFFSET_FW_NOSAVE	= 0,
	OFFSET_FW_SDC		= 1,
	OFFSET_FW_SUB		= 2,
	OFFSET_FW_MAIN		= 3,
	OFFSET_FW_SVC		= 4,
};

enum offset_fac_data_type {
	OFFSET_FAC_DATA_NO	= 0,
	OFFSET_FAC_DATA_CM	= 1,
	OFFSET_FAC_DATA_CM2	= 2,
	OFFSET_FAC_DATA_CM3	= 3,
	OFFSET_FAC_DATA_MISCAL	= 5,
	OFFSET_FAC_DATA_SELF_FAIL	= 7,
};

enum notify_set_scan_mode {
	DISABLE_TSP_SCAN_BLOCK		= 0,
	ENABLE_TSP_SCAN_BLOCK		= 1,
	ENABLE_SPEN_CHARGING_MODE	= 2,
	DISABLE_SPEN_CHARGING_MODE	= 3,
	ENABLE_SPEN_IN			= 4,
	ENABLE_SPEN_OUT			= 5,
};

enum coord_action {
	SEC_TS_COORDINATE_ACTION_NONE		= 0,
	SEC_TS_COORDINATE_ACTION_PRESS		= 1,
	SEC_TS_COORDINATE_ACTION_MOVE		= 2,
	SEC_TS_COORDINATE_ACTION_RELEASE		= 3,
	SEC_TS_COORDINATE_ACTION_FORCE_RELEASE	= 4,
};

#define SEC_TS_LFD_CTRL_LOCK_TIME	500	/* msec */
#define SEC_TS_WAKE_LOCK_TIME		500	/* msec */

enum lfd_lock_ctrl {
	SEC_TS_LFD_CTRL_LOCK = 0,
	SEC_TS_LFD_CTRL_UNLOCK,
};

enum notify_tsp_type {
	MAIN_TOUCHSCREEN = 0,
	SUB_TOUCHSCREEN,
};

enum sec_ts_irq_state {
	SEC_INPUT_IRQ_ENABLE = 0,
	SEC_INPUT_IRQ_DISABLE = 1,
	SEC_INPUT_IRQ_DISABLE_NOSYNC = 2,
};

struct sec_ts_grip_data {
	u8 edgehandler_direction;
	int edgehandler_start_y;
	int edgehandler_end_y;
	u16 edge_range;
	u8 deadzone_up_x;
	u8 deadzone_dn_x;
	int deadzone_y;
	u8 deadzone_dn2_x;
	int deadzone_dn_y;
	u8 landscape_mode;
	int landscape_edge;
	u16 landscape_deadzone;
	u16 landscape_top_deadzone;
	u16 landscape_bottom_deadzone;
	u16 landscape_top_gripzone;
	u16 landscape_bottom_gripzone;
};

struct sec_ts_coordinate {
	u8 id;
	u8 ttype;
	u8 action;
	u16 x;
	u16 y;
	u16 p_x;
	u16 p_y;
	u8 z;

	u16 mcount;
	u8 major;
	u8 minor;
	bool palm;
	int palm_count;
	u8 left_event;
	u8 noise_level;
	u8 max_strength;
	u8 hover_id_num;
	u8 noise_status;
	u8 freq_id;
	u8 awd;
	u8 fod_debug;
	u8 freq1_noise_level;
	u8 freq2_noise_level;
	u8 freq3_noise_level;
	u8 node_count;
};

struct sec_ts_aod_data {
	u16 rect_data[4];
	u16 active_area[3];
};

struct sec_ts_fod_data {
	bool set_val;
	u16 rect_data[4];

	u8 vi_x;
	u8 vi_y;
	u8 vi_size;
	u8 vi_data[SEC_TS_MAX_STR];
	u8 vi_event;
	u8 press_prop;
};

enum sec_ts_fod_vi_method {
	CMD_SYSFS = 0,
	CMD_IRQ = 1,
};

typedef enum SEC_TS_INIT_DATA_TYPE {
	SEC_TS_INIT_DATA_ALL = 0,
	SEC_TS_INIT_IRQ_EMPTY_COUNT,
} SEC_TS_INIT_DATA_TYPE;

#define SEC_INPUT_HW_PARAM_SIZE		512

struct sec_ts_hw_param_data {
	unsigned char ito_test[4];
	bool check_multi;
	unsigned int multi_count;
	unsigned int wet_count;
	unsigned int noise_count;
	unsigned int comm_err_count;
	unsigned int checksum_result;
	unsigned int all_finger_count;
	unsigned int all_aod_tap_count;
	unsigned int all_spay_count;
	unsigned int particle_detect_count;
	int mode_change_failed_count;
	int ic_reset_count;
	int force_recal_count;
};

struct sec_ts_mode_support {
	bool fod;
	bool fod_lp;
	bool fod_control;
	bool dex;
	bool ear_detect;
};

struct sec_ts_mode_on {
	bool glove;
	bool cover;
	bool force_wirelesscharging;
	bool deadzone;
	bool singletap;
	bool fod_lowpower;
	bool sip;
	bool dex;
	bool pocket;
	bool game;
	bool fast_response;
	bool snote;
	bool fod_icon;
	bool particle;
	bool lp_test;
};

struct sec_ts_mode_type {
	u8 lowpower;
	u8 sponge;
	u8 ear_detect; /* 00: off, 01:Mutual, 10:Self, 11: Mutual+Self */
	u8 cover; /* sec_cover_type */
	u8 debug; /* SEC_TS_DEBUG : Print event contents */
	u8 low_sensitivity; /* 0: exit  1: default low sensitivity  2: debug  3: debug */
	u8 wireless_charging; /* wireless_charger_param */
	u16 wireless_charging_freq; /* wireless charger frequency */
	int grip;
	int refresh_rate;
};

struct sec_ts_mode {
	struct sec_ts_mode_support support;
	struct sec_ts_mode_on on;
	struct sec_ts_mode_type type;
};

struct sec_ts_ic_current {
	u16 status;
	int wet;
	int noise;
	int freq_id; /* for debug app */
};

struct sec_ts_rawdata {
	bool support;
	bool support_aivf;
	bool support_palm;
	bool support_apd;
	bool support_awd;
	bool use_self_data;

	bool enable;
	int custom_size;
	int buf_size;
};

struct sec_ts_vendor_op {
	void (*init)(void *data);
	int (*probe)(struct device *dev);
	int (*enable)(struct device *dev);
	int (*disable)(struct device *dev);

	int (*start_device)(void *data);
	int (*stop_device)(void *data);


	int (*lpmode)(void *data, u8 mode);

	int (*stui_tsp_enter)(void);
	int (*stui_tsp_exit)(void);
	int (*stui_tsp_type)(void);

	void (*init_data)(struct device *dev, SEC_TS_INIT_DATA_TYPE type);
};
#endif //_SEC_TS_DATA_H_
