/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_input_platform_data.h
 *
 * Core file for Samsung input device driver for multi device
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_INPUT_PLATFORM_DATA_H_
#define _SEC_INPUT_PLATFORM_DATA_H_

#include <linux/completion.h>
#include <linux/device.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/spi/spi.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/kernel.h>
#include <linux/notifier.h>
#include <linux/of_gpio.h>
#include <linux/pinctrl/consumer.h>
#include <linux/pm_wakeup.h>
#include <linux/power_supply.h>
#include <linux/regulator/consumer.h>
#include <linux/string.h>
#include <linux/workqueue.h>

#include "sec_input_cmd.h"
#include "sec_input_sysfs.h"
#include "sec_ts_data.h"

#define STR_PLATFORM_SIGNATURE "(pdata)"
struct sec_ts_fold;

struct sec_ts_plat_data {
	struct device *dev; /*vendor device*/
	struct input_dev *input_dev;  /*input device*/
	struct device *sec_dev; /*sec class device*/
	char sign[8];

	char *firmware_name;
	u8 *external_firmware_data;
	int external_firmware_size;
	u8 img_version_of_ic[SEC_INPUT_FW_INDEX_MAX];
	u8 img_version_of_bin[SEC_INPUT_FW_INDEX_MAX];

	unsigned int irq_gpio;
	int gpio_spi_cs;
	int gpio_reset;
	int i2c_burstmax;
	int bringup;

	bool regulator_boot_on;
	bool power_enabled;
	union power_supply_propval psy_value;
	struct power_supply *psy;

	atomic_t enabled;
	atomic_t power_state;
	atomic_t shutdown_called;

	struct regulator *dvdd;
	struct regulator *avdd;
	struct pinctrl *pinctrl;

	int (*pinctrl_configure)(struct sec_ts_plat_data *pdata, bool on);
	int (*power)(struct sec_ts_plat_data *pdata, bool on);

	int (*start_device)(void *data);
	int (*stop_device)(void *data);
	int (*lpmode)(void *data, u8 mode);
	void (*init)(void *data);
	int (*stui_tsp_enter)(void);
	int (*stui_tsp_exit)(void);
	int (*stui_tsp_type)(void);
	int (*probe)(struct device *dev);
	int (*enable)(struct device *dev);
	int (*disable)(struct device *dev);
	struct mutex enable_mutex;

	int irq;
	atomic_t irq_enabled;
	struct mutex irq_lock;
	int irq_empty_count;

	struct device *bus_master;

	bool probe_done;

	bool chip_on_board;
	bool enable_sysinput_enabled;
	bool not_support_io_ldo;
	bool not_support_vdd;
	bool support_vbus_notifier;
	int dev_extra_event_buffer;

	bool work_queue_probe_enabled;
	bool first_booting_disabled;
	int work_queue_probe_delay;
	struct work_struct probe_work;
	struct workqueue_struct *probe_workqueue;
	bool probe_work_called;

	struct work_struct irq_work;
	struct workqueue_struct *irq_workqueue;
	struct completion resume_done;
	struct wakeup_source *sec_ws;

	struct delayed_work interrupt_notify_work;

	bool charger_flag;
	struct work_struct vbus_notifier_work;
	struct workqueue_struct *vbus_notifier_workqueue;
	struct notifier_block vbus_nb;
	struct notifier_block ccic_nb;
	bool otg_flag;
	bool vbus_notifier_init_flag;

	s64 probe_time;
	s64 enable_time;
	bool use_common_update_check;

	struct sec_cmd_data cmd_data;
	struct sec_sysfs_data sysfs_data;

	//touch: struct sec_touch_data----------------------->
	struct input_dev *input_dev_pad;
	struct input_dev *input_dev_proximity;

	struct sec_ts_vendor_op vendor_op;
	struct sec_ts_mode mode;  /*set of mode variables*/
	struct sec_ts_ic_mode_status ic_mode_status;
	struct sec_ts_ic_current ic_current;

	struct sec_ts_coordinate coord[SEC_TS_SUPPORT_TOUCH_COUNT];
	struct sec_ts_coordinate prev_coord[SEC_TS_SUPPORT_TOUCH_COUNT];
	struct sec_ts_coordinate peak_coord[SEC_TS_SUPPORT_TOUCH_COUNT];

	struct sec_ts_fod_data fod_data;
	struct sec_ts_aod_data aod_data;
	struct sec_ts_aod_data aod_noti_data;
	struct sec_ts_grip_data grip_data;

	struct sec_ts_hw_param_data hw_param;

	struct sec_ts_fold *fold;
	void (*set_grip_data)(struct device *dev, u8 flag);


	atomic_t secure_enabled;
	atomic_t secure_pending_irqs;
	struct completion secure_powerdown;
	struct completion secure_interrupt;
#if IS_ENABLED(CONFIG_INPUT_SEC_TRUSTED_TOUCH)
	struct sec_trusted_touch *pvm;
#endif

	struct sec_ts_ic_info ic_info;
	struct sec_ts_rawdata rawdata;
	int ss_touch_num;
	char *firmware_name_mp;/* for novatek ic */
	u8 prox_power_off;
	bool fill_slot;
	char location[SEC_TS_LOCATION_DETECT_SIZE];

	u32 area_indicator;
	u32 area_navigation;
	u32 area_edge;

	u8 tsp_temperature_data;
	bool tsp_temperature_data_skip;
	int (*set_temperature)(struct device *dev, u8 temperature_data);

	int touch_count;
	unsigned int palm_flag;
	bool blocking_palm;
	atomic_t touch_noise_status;
	atomic_t touch_pre_noise_status;

	bool support_dex;
	bool support_ear_detect;
	bool support_fod;
	bool support_fod_lp_mode;
	bool support_fod_control;
	bool enable_settings_aot;
	bool support_refresh_rate_mode;
	bool support_vrr;
	bool support_open_short_test;
	bool support_mis_calibration_test;
	bool support_wireless_tx;
	bool support_lightsensor_detect;
	bool support_input_monitor;


	bool support_always_on;

	bool prox_lp_scan_enabled;
	bool support_touchscreen_lid_switch;
	bool support_particle_detection;

	int (*set_charger_mode)(struct device *dev, bool on);

	int always_lpm;

	u32 print_info_cnt_release;
	u32 print_info_cnt_open;
	u8 panel_index;
	//touch<--------------------


	//wacom : struct sec_wacom_data ---------->
	int support_dual_garage;
	int max_pressure;
	int max_height;
	int max_x;
	int max_y;
	int max_x_tilt;
	int max_y_tilt;
	//wacom<----------
};

/* Type alias for backward compatibility */
typedef struct sec_ts_plat_data sec_input_platform_data;

static inline struct device *sec_device_of_platform(sec_input_platform_data *pdata)
{
	if (IS_ERR_OR_NULL(pdata))
		return NULL;
	return pdata->sec_dev;
}
static inline struct device *sec_device_of_cmd(struct sec_cmd_data *cdata)
{
	if (IS_ERR_OR_NULL(cdata))
		return NULL;
	sec_input_platform_data *pdata = container_of(cdata, sec_input_platform_data, cmd_data);

	return pdata->sec_dev;
}
static inline struct device *vendor_device_of_cmd(struct sec_cmd_data *cdata)
{
	if (IS_ERR_OR_NULL(cdata))
		return NULL;
	return cdata->vendor_dev;
}
static inline void *platform_of_sec_device(struct device *dev/*sec device*/)
{
	if (IS_ERR_OR_NULL(dev))
		return NULL;
	sec_input_platform_data *pdata = dev_get_drvdata(dev);

	if (strncmp(STR_PLATFORM_SIGNATURE, pdata->sign, strlen(STR_PLATFORM_SIGNATURE)) == 0)
		return (void *)pdata;
	else
		return NULL;
}
static inline sec_input_platform_data *platform_of_cmd(struct sec_cmd_data *cdata)
{
	if (IS_ERR_OR_NULL(cdata))
		return NULL;
	return cdata->vendor_dev->platform_data;
}
static inline void *vendor_of_sec_device(struct device *dev/*sec device*/)
{
	if (IS_ERR_OR_NULL(dev))
		return NULL;
	return dev_get_drvdata(((sec_input_platform_data *)dev_get_drvdata(dev))->dev);
}
static inline void *vendor_of_cmd(struct sec_cmd_data *cdata)
{
	if (IS_ERR_OR_NULL(cdata))
		return NULL;
	return dev_get_drvdata(cdata->vendor_dev);
}
static inline struct sec_cmd_data *cmd_of_sec_device(struct device *dev/*sec device*/)
{
	if (IS_ERR_OR_NULL(dev))
		return NULL;
	return &(((sec_input_platform_data *)dev_get_drvdata(dev))->cmd_data);
}
static inline struct sec_cmd_data *cmd_of_platform(sec_input_platform_data *pdata)
{
	if (IS_ERR_OR_NULL(pdata))
		return NULL;
	return &pdata->cmd_data;
}
#endif /* _SEC_INPUT_PLATFORM_DATA_H_ */
