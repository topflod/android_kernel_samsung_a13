/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_input_common.h
 *
 * Core file for Samsung input device driver
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_INPUT_COMMON_H_
#define _SEC_INPUT_COMMON_H_

#include <linux/version.h>
#if (KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE)
#include <asm/unaligned.h>
#else
#include <linux/unaligned.h>
#endif
#include <linux/device.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/platform_device.h>
#include <linux/vmalloc.h>
#include <linux/workqueue.h>
#include <linux/proc_fs.h>
#include <linux/errno.h>
#include <linux/sched/clock.h>
#include <linux/rtc.h>
#include <linux/delay.h>

#if IS_ENABLED(CONFIG_SEC_ABC)
#include <linux/sti/abc_common.h>
#endif

#if IS_ENABLED(CONFIG_VBUS_NOTIFIER) && !IS_ENABLED(CONFIG_SUPPORT_USB_MULTIPORT)
#include <linux/vbus_notifier.h>
#if IS_ENABLED(CONFIG_USB_TYPEC_MANAGER_NOTIFIER)
#include <linux/usb/typec/manager/usb_typec_manager_notifier.h>
#endif
#endif

#include "sec_input.h"
#include "sec_input_uevent.h"
#include "sec_input_interface.h"
#include "sec_input_platform_data.h"

#define SEC_CLASS_DEVT_TSP		10
#define SEC_CLASS_DEVT_TKEY		11
#define SEC_CLASS_DEVT_WACOM		12
#define SEC_CLASS_DEVT_SIDEKEY		13
#define SEC_CLASS_DEV_NAME_TSP		"tsp"
#define SEC_CLASS_DEV_NAME_TKEY		"sec_touchkey"
#define SEC_CLASS_DEV_NAME_WACOM	"sec_epen"
#define SEC_CLASS_DEV_NAME_SIDEKEY	"sec_sidekey"
#define SEC_CLASS_DEVT_TSP1		15
#define SEC_CLASS_DEVT_TSP2		16
#define SEC_CLASS_DEV_NAME_TSP1		"tsp1"
#define SEC_CLASS_DEV_NAME_TSP2		"tsp2"
#define SEC_CLASS_DEVT_TOUCHPAD		17
#define SEC_CLASS_DEV_NAME_TOUCHPAD	"sec_touchpad"
#define SEC_CLASS_DEVT_KEYBOARD		18
#define SEC_CLASS_DEV_NAME_KEYBOARD	"sec_keypad"
#if (KERNEL_VERSION(5, 14, 0) <= LINUX_VERSION_CODE)
#include <linux/devm-helpers.h>
#define SEC_INPUT_INIT_WORK(dev, work, func)	devm_work_autocancel(dev, work, func)
#else
#define SEC_INPUT_INIT_WORK(dev, work, func)	INIT_WORK(work, func)
#endif

/*
 * for input_event_codes.h
 */
#define KEY_HOT			252
#define KEY_WAKEUP_UNLOCK	253	/* Wake-up to recent view, ex: AOP */
#define KEY_RECENT		254
#define KEY_WATCH		550	/* Premium watch: 2finger double tap */
#define KEY_EMERGENCY		0x2a0
#define KEY_INT_CANCEL		0x2be	/* for touch event skip */
#define KEY_DEX_ON		0x2bd
#define KEY_AI_HOT		0x2F8	/* ai hot key */

/* Switch events */
#if (KERNEL_VERSION(5, 10, 0) <= LINUX_VERSION_CODE)
#define SW_FLIP	0x10  /* set = flip cover open, close*/
#define SW_PEN_INSERT			0x0f	/* set = pen insert, remove */
#else
#define SW_FLIP	0x15  /* set = flip cover open, close*/
#define SW_PEN_INSERT			0x13	/* set = pen insert, remove */
#endif
#define SW_PEN_REVERSE_INSERT	0x0d	/* set = pen reverse insert, remove */

#define EXYNOS_DISPLAY_INPUT_NOTIFIER ((IS_ENABLED(CONFIG_EXYNOS_DPU30) || IS_ENABLED(CONFIG_DRM_SAMSUNG_DPU)) && IS_ENABLED(CONFIG_PANEL_NOTIFY))

enum display_state {
	DISPLAY_STATE_SERVICE_SHUTDOWN = -1,
	DISPLAY_STATE_NONE = 0,
	DISPLAY_STATE_OFF,
	DISPLAY_STATE_ON,
	DISPLAY_STATE_DOZE,
	DISPLAY_STATE_DOZE_SUSPEND,
	DISPLAY_STATE_LPM_OFF = 20,
	DISPLAY_STATE_FORCE_OFF,
	DISPLAY_STATE_FORCE_ON,
};

enum display_event {
	DISPLAY_EVENT_EARLY = 0,
	DISPLAY_EVENT_LATE,
};

enum input_device_type {
	/* touch */
	INPUT_DEVICE_TYPE_TOUCH = 0,
	INPUT_DEVICE_TYPE_DEX_TOUCHPAD,
	INPUT_DEVICE_TYPE_PROXIMITY,

	/* touchpad */
	INPUT_DEVICE_TYPE_TOUCHPAD,

	/* wacom */
	INPUT_DEVICE_TYPE_WACOM,

	/* keyboard */
	INPUT_DEVICE_TYPE_KEYBOARD,

	INPUT_DEVICE_TYPE_MAX,
};

enum sec_input_error {
	SEC_ERROR = -1,
	SEC_SUCCESS = 0,
	SEC_SKIP = 1,
	SEC_FORCE = 2,
};

enum sec_input_regulator_type {
	REGULATOR_TYPE_DVDD = 0,
	REGULATOR_TYPE_AVDD,
};

#if IS_ENABLED(CONFIG_DISPLAY_SAMSUNG)
extern int get_lcd_attached(char *mode);
#endif

#if IS_ENABLED(CONFIG_EXYNOS_DPU30) || IS_ENABLED(CONFIG_MCD_PANEL) || IS_ENABLED(CONFIG_USDM_PANEL)
extern int get_lcd_info(char *arg);
#endif

#if IS_ENABLED(CONFIG_SMCDSD_PANEL)
extern unsigned int lcdtype;
#endif

#define SEC_NULL_RETURN(data) \
	do { \
		if (IS_ERR_OR_NULL(data)) { \
			return; \
		} \
	} while (0)
#define SEC_NULL_RETURN_ERR(data) \
	do { \
		if (IS_ERR_OR_NULL(data)) { \
			return SEC_ERROR; \
		} \
	} while (0)
#define SEC_NULL_RETURN_NULL(data) \
	do { \
		if (IS_ERR_OR_NULL(data)) { \
			return NULL; \
		} \
	} while (0)
#define SEC_NULL_RETURN_ZERO(data) \
	do { \
		if (IS_ERR_OR_NULL(data)) { \
			return 0; \
		} \
	} while (0)
/*
 * sec Log
 */
#define SECLOG				"[sec_input]"
#define INPUT_MODULE_INFO_BUF_SIZE	64
#define INPUT_LOG_BUF_SIZE			512
#define INPUT_TCLM_LOG_BUF_SIZE		64
#define INPUT_DEBUG_INFO_SIZE		1024
#define INPUT_FW_NAME_SIZE			256

#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
#include "sec_input_log.h"

#define input_dbg(mode, dev, fmt, ...)						\
({										\
	dev_dbg(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
	sec_input_log(mode, dev, fmt, ## __VA_ARGS__);				\
})
#define input_info(mode, dev, fmt, ...)						\
({										\
	dev_info(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
	sec_input_log(mode, dev, fmt, ## __VA_ARGS__);				\
})
#define input_err(mode, dev, fmt, ...)						\
({										\
	dev_err(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
	sec_input_log(mode, dev, fmt, ## __VA_ARGS__);				\
})
#define input_err_probe(mode, dev, err, fmt, ...)				\
({										\
	dev_err_probe(dev, err, SECLOG " " fmt, ## __VA_ARGS__);		\
	sec_input_log(mode, dev, fmt, ## __VA_ARGS__);				\
})
#define input_fail_hist(mode, dev, fmt, ...)					\
({										\
	dev_err(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
	sec_input_fail_hist_log(mode, dev, fmt, ## __VA_ARGS__);		\
})
#define input_raw_info(mode, dev, fmt, ...)					\
({										\
	dev_info(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
	sec_input_raw_info_log(mode, dev, fmt, ## __VA_ARGS__);			\
})
#define input_raw_data_clear(dev) sec_input_clear_raw_info_log(dev)
#define input_log_fix()	sec_input_log_fix()
#else
#define input_dbg(mode, dev, fmt, ...)						\
({										\
	dev_dbg(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
})
#define input_info(mode, dev, fmt, ...)						\
({										\
	dev_info(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
})
#define input_err(mode, dev, fmt, ...)						\
({										\
	dev_err(dev, SECLOG " " fmt, ## __VA_ARGS__);				\
})
#define input_err_probe(mode, dev, err, fmt, ...)				\
({										\
	dev_err_probe(dev, err, SECLOG " " fmt, ## __VA_ARGS__);		\
})
#define input_fail_hist(mode, dev, fmt, ...) input_err(mode, dev, fmt, ## __VA_ARGS__)
#define input_raw_info(mode, dev, fmt, ...) input_info(mode, dev, fmt, ## __VA_ARGS__)
#define input_log_fix()	{}
#define input_raw_data_clear(dev) {}
#endif

/* Type alias for backward compatibility */
typedef struct sec_ts_plat_data sec_input_platform_data;

void sec_input_unregister_vbus_notifier(sec_input_platform_data *pdata);
void sec_input_register_vbus_notifier(sec_input_platform_data *pdata);

/* input.c */
void *sec_input_alloc_platform_data(struct device *dev/*vendor dev*/, enum input_device_type type);
bool sec_input_cmp_ic_status(sec_input_platform_data *pdata, int check_bit);
int sec_input_power(sec_input_platform_data *pdata, bool on);
int sec_input_pinctrl_configure(sec_input_platform_data *pdata, bool on);

#if IS_ENABLED(CONFIG_VBUS_NOTIFIER)
int sec_input_vbus_notification(struct notifier_block *nb, unsigned long cmd, void *data);
void sec_input_vbus_notification_work(struct work_struct *work);
#endif
void sec_input_probe_work_remove(struct sec_ts_plat_data *pdata);
void sec_input_probe_work(struct work_struct *work);
int sec_input_enable_device(sec_input_platform_data *pdata);
int sec_input_disable_device(sec_input_platform_data *pdata);
void sec_input_utc_marker(sec_input_platform_data *pdata, const char *annotation);
void sec_delay(unsigned int ms);
#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
void sec_input_log(bool mode, struct device *dev, char *fmt, ...);
void sec_input_fail_hist_log(bool mode, struct device *dev, char *fmt, ...);
void sec_input_raw_info_log(bool mode, struct device *dev, char *fmt, ...);
void sec_input_clear_raw_info_log(struct device *dev);
#endif

/* input_parsedt.c */
int sec_input_refresh_firmware_name(sec_input_platform_data *pdata);
int sec_input_parse_dt(sec_input_platform_data *pdata);
int sec_input_get_lcd_id(sec_input_platform_data *pdata);
int sec_ts_fold_parse_dt(struct device *dev);
int sec_input_lcd_parse_panel_id(char *panel_id);
int sec_input_get_lpcharge_state(struct device *dev);

/* input_report */
int sec_input_device_register(struct device *dev/*vendor dev*/, void *data, int type);

/* input_irq */
void sec_input_irq_enable(sec_input_platform_data *pdata);
void sec_input_irq_disable(sec_input_platform_data *pdata);
void sec_input_irq_disable_nosync(sec_input_platform_data *pdata);
enum sec_input_error sec_input_handler_start(sec_input_platform_data *pdata);
void sec_input_handler_wait_resume_work(struct work_struct *work);

#endif /* _SEC_INPUT_COMMON_H_ */
