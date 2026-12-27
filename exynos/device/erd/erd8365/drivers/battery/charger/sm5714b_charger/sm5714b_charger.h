/*
 * sm5714b-charger.h - header file of SM5714B Charger device driver
 *
 * Copyright (C) 2017 Samsung Electronics Co.Ltd
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 */

#ifndef __SM5714B_CHARGER_H__
#define __SM5714B_CHARGER_H__

#if IS_ENABLED(CONFIG_MFD_SM5714B)
#include <linux/mfd/sm/sm5714b/sm5714b.h>
#include <linux/mfd/sm/sm5714b/sm5714b-private.h>
#else
#include "sm5714b_fake_mfd_chg.h"
#endif

#include "../../common/sec_charging_common.h"
#include <linux/types.h>

enum {
	CHIP_ID = 0,
	DATA = 1,
	DATA_1 = 2,
	EN_BYPASS_MODE = 3,
};

enum {
	EN_SHIPMODE_FORCED = 0,
	EN_SHIPMODE_AUTO,
	EN_SHIPMODE_VIO,
	EN_SHIPMODE_BYPASS,
	EN_SHIPMODE_MAX,
};

ssize_t sm5714b_chg_show_attrs(struct device *dev,
				struct device_attribute *attr, char *buf);

ssize_t sm5714b_chg_store_attrs(struct device *dev,
				struct device_attribute *attr, const char *buf, size_t count);

#define SM5714B_CHARGER_ATTR(_name)				\
{							                    \
	.attr = {.name = #_name, .mode = 0664},	    \
	.show = sm5714b_chg_show_attrs,			    \
	.store = sm5714b_chg_store_attrs,			\
}

enum {
	AICL_TH_V_4_7   = 0x0,
	AICL_TH_V_4_4   = 0x1,
	AICL_TH_V_4_5   = 0x2,
	AICL_TH_V_4_6   = 0x3,
};

enum {
	DISCHG_LIMIT_C_5_4   = 0x0,
	DISCHG_LIMIT_C_6_0   = 0x1,
	DISCHG_LIMIT_C_7_0   = 0x2,
	DISCHG_LIMIT_C_9_0   = 0x3,
	DISCHG_LIMIT_C_14_0  = 0x4,
	DISCHG_LIMIT_C_15_0  = 0x5,
	DISCHG_LIMIT_C_16_0  = 0x6,
};

enum {
	DISCHG_TIME_MS_24    = 0x0,
	DISCHG_TIME_MS_100   = 0x1,
	DISCHG_TIME_MS_200   = 0x2,
	DISCHG_TIME_MS_400   = 0x3,
};

enum {
	VIO_SHIP_IN_TIME_S_0		= 0x0,
	VIO_SHIP_IN_TIME_S_10		= 0x1,
	VIO_SHIP_IN_TIME_S_90		= 0x2,
	VIO_SHIP_IN_TIME_S_180		= 0x3,
};


enum {
	FORCED_SHIP_IN_TIME_S_1		= 0x0,
	FORCED_SHIP_IN_TIME_S_16	= 0x1,
	FORCED_SHIP_IN_TIME_S_32	= 0x2,
	FORCED_SHIP_IN_TIME_S_192	= 0x3,
};

enum {
	AUTO_SHIP_IN_TIME_S_0		= 0x0,
	AUTO_SHIP_IN_TIME_S_16		= 0x1,
	AUTO_SHIP_IN_TIME_S_32		= 0x2,
	AUTO_SHIP_IN_TIME_S_192		= 0x3,
};

enum {
	AUTO_SHIP_VREF_V_2_6		= 0x0,
	AUTO_SHIP_VREF_V_2_7		= 0x1,
	AUTO_SHIP_VREF_V_2_8		= 0x2,
	AUTO_SHIP_VREF_V_2_9		= 0x3,
	AUTO_SHIP_VREF_V_3_0		= 0x4,
	AUTO_SHIP_VREF_V_3_1		= 0x5,
	AUTO_SHIP_VREF_V_3_2		= 0x6,
	AUTO_SHIP_VREF_V_3_3		= 0x7,
	AUTO_SHIP_VREF_V_3_4		= 0x8,
	AUTO_SHIP_VREF_V_3_5		= 0x9,
	AUTO_SHIP_VREF_V_3_6		= 0xA,
	AUTO_SHIP_VREF_V_3_7		= 0xB,
	AUTO_SHIP_VREF_V_3_8		= 0xC,
	AUTO_SHIP_VREF_V_3_9		= 0xD,
	AUTO_SHIP_VREF_V_4_0		= 0xE,
};

enum {
	WDT_TIME_S_30   = 0x0,
	WDT_TIME_S_60   = 0x1,
	WDT_TIME_S_90   = 0x2,
	WDT_TIME_S_120  = 0x3,
};

enum {
	TOPOFF_TIME_M_10 = 0x0,
	TOPOFF_TIME_M_20 = 0x1,
	TOPOFF_TIME_M_30 = 0x2,
	TOPOFF_TIME_M_45 = 0x3,
};

enum {
	DISOCW_TIME_US_62  = 0x0,
	DISOCW_TIME_US_235 = 0x1,
	DISOCW_TIME_MS_12  = 0x2,
	DISOCW_TIME_MS_23  = 0x3,
};

enum {
	DISOCW_RESET_TIME_US_7   = 0x0,
	DISOCW_RESET_TIME_US_171 = 0x1,
	DISOCW_RESET_TIME_US_338 = 0x2,
	DISOCW_RESET_TIME_US_603 = 0x3,
};

enum {
	VBATDISCHG_V_2_3 = 0x0,
	VBATDISCHG_V_2_5 = 0x1,
	VBATDISCHG_V_2_6 = 0x2,
	VBATDISCHG_V_2_8 = 0x3,
};

enum {
	VBATDISCHG_TIME_US_4P2 = 0x0,
	VBATDISCHG_TIME_US_10P3 = 0x1,
};

enum {
	VBATDISCHG_RESET_TIME_US_3P4 = 0x0,
	VBATDISCHG_RESET_TIME_US_208 = 0x1,
};

enum {
	IBATDISCHG_TIME_S_0P94 = 0x0,
	IBATDISCHG_TIME_S_1P56 = 0x1,
	IBATDISCHG_TIME_S_2P18 = 0x2,
};

enum {
	IBATDISCHG_RESET_TIME_US_500  = 0x0,
	IBATDISCHG_RESET_TIME_US_1000 = 0x1,
};

enum {
	IBATDISCHG_A_6 = 0x0,
	IBATDISCHG_A_7 = 0x1,
};

struct sm5714b_charger_platform_data {
	int chg_float_voltage;
	char *fuelgauge_name;
	int chg_ocp_current;
	int chg_lxslope;
	bool chg_float_voltage_down_en;
	int chg_float_voltage_down_offset_mv;
#if IS_ENABLED(CONFIG_USE_POGO)
	unsigned int gpio_pogo_int;
	unsigned int irq_pogo_int;
#endif
	bool boosting_voltage_aicl;
	int aicl_work_delay; /*ms*/
	bool ovp_bypass_mode;
	bool chg_disocp_en;
	int chg_disocp_time;
	int chg_vbatdischg[4];
	int chg_ibatdischg[4];
	int chg_disocw[3];
};

#define REDUCE_CURRENT_STEP			100
#define MINIMUM_INPUT_CURRENT			300

struct sm5714b_charger_data {
	struct device *dev;
	struct i2c_client *i2c;
	struct mutex charger_mutex;

	struct sm5714b_platform_data *sm5714b_pdata;
	struct sm5714b_charger_platform_data *pdata;
	struct power_supply	*psy_chg;
	struct power_supply	*psy_otg;

	atomic_t	shutdown_cnt;

	int read_reg;

	int status;
	int cable_type;
	int input_current;
	int charging_current;
	int topoff_current;
	int float_voltage;
	int charge_mode;
	int unhealth_cnt;
	bool is_charging;
	bool otg_on;
	int ari_cnt;
	bool spcom;

	/* sm5714b Charger-IRQs */
	int irq_vbuspok;
	int irq_aicl;
	int irq_vsysovp;
	int irq_otgfail;

	int irq_batovp;
	int irq_done;
	int irq_vbusuvlo;

	int pmic_rev;

	/* for slow-rate-charging noti */
	bool slow_rate_chg_mode;
	int slow_charging_current_standard;
	struct workqueue_struct *wqueue;
	struct delayed_work aicl_work;
	struct wakeup_source *aicl_ws;

	struct delayed_work vbatreg_autodown_work;
	int pre_charge_mode;
	int autodown_cnt;
	struct wakeup_source *vbatreg_autodown_ws;
#if IS_ENABLED(CONFIG_USE_POGO)
	struct delayed_work pogo_init_work;
	struct delayed_work pogo_detect_work;
	struct wakeup_source *pogo_det_ws;
#endif
};

#endif  /* __SM5714B_CHARGER_H__ */
