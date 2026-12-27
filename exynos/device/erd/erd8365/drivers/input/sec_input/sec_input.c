// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "sec_input_common.h"
#include "sec_ts.h"

bool sec_input_cmp_ic_status(sec_input_platform_data *pdata, int check_bit)
{
	if (MODE_TO_CHECK_BIT(atomic_read(&pdata->power_state)) & check_bit)
		return true;

	return false;
}
EXPORT_SYMBOL(sec_input_cmp_ic_status);

void sec_input_probe_work_remove(sec_input_platform_data *pdata)
{
	if (pdata == NULL)
		return;

	if (!pdata->work_queue_probe_enabled) {
		input_err(true, pdata->dev, "%s: work_queue_probe_enabled is false\n", __func__);
		return;
	}

	if (pdata->probe_workqueue == NULL) {
		input_err(true, pdata->dev, "%s: probe_workqueue is NULL\n", __func__);
		return;
	}

	cancel_work_sync(&pdata->probe_work);
	flush_workqueue(pdata->probe_workqueue);
	destroy_workqueue(pdata->probe_workqueue);
}
EXPORT_SYMBOL(sec_input_probe_work_remove);

void sec_input_probe_work(struct work_struct *work)
{
	struct sec_ts_plat_data *pdata = container_of(work, struct sec_ts_plat_data, probe_work);
	int ret = 0;

	if (pdata->probe == NULL) {
		input_err(true, pdata->dev, "%s: probe function is null\n", __func__);
		return;
	}

	sec_delay(pdata->work_queue_probe_delay);

	pdata->probe_work_called = true;
	ret = pdata->probe(pdata->dev);
	if (pdata->first_booting_disabled && ret == 0) {
		input_info(true, pdata->dev, "%s: first_booting_disabled.\n", __func__);
		pdata->disable(pdata->dev);
	}
}

int sec_input_pinctrl_configure(sec_input_platform_data *pdata, bool on)
{
	struct pinctrl_state *state;

	input_info(true, pdata->dev, "%s: %s\n", __func__, on ? "ACTIVE" : "SUSPEND");

	if (IS_ERR_OR_NULL(pdata->pinctrl)) {
		input_err(true, pdata->dev, "%s: pinctrl is null\n", __func__);
		return 0;
	}

	if (sec_ts_is_secure_mode(pdata))
		return 0;

	if (on) {
		state = pinctrl_lookup_state(pdata->pinctrl, "on_state");
		if (IS_ERR(pdata->pinctrl))
			input_err(true, pdata->dev, "%s: could not get active pinstate\n", __func__);
	} else {
		state = pinctrl_lookup_state(pdata->pinctrl, "off_state");
		if (IS_ERR(pdata->pinctrl))
			input_err(true, pdata->dev, "%s: could not get suspend pinstate\n", __func__);
	}

	if (!IS_ERR_OR_NULL(state))
		return pinctrl_select_state(pdata->pinctrl, state);

	return 0;
}
EXPORT_SYMBOL(sec_input_pinctrl_configure);

int sec_input_power(sec_input_platform_data *pdata, bool on)
{
	int ret = 0;
	char str_dvdd[10];
	char str_avdd[10];

	if (pdata->power_enabled == on) {
		input_info(true, pdata->dev, "%s: power_enabled %d\n", __func__, pdata->power_enabled);
		return ret;
	}

	if (on) {
		if (!pdata->not_support_io_ldo) {
			if (!IS_ERR_OR_NULL(pdata->dvdd)) {
				ret = regulator_enable(pdata->dvdd);
				if (ret) {
					input_err(true, pdata->dev, "%s: Failed to enable dvdd: %d\n", __func__, ret);
					goto out;
				}

				sec_delay(1);
			}
		}
		if (!IS_ERR_OR_NULL(pdata->avdd)) {
			ret = regulator_enable(pdata->avdd);
			if (ret) {
				input_err(true, pdata->dev, "%s: Failed to enable avdd: %d\n", __func__, ret);
				goto out;
			}
		}
	} else {
		if (!IS_ERR_OR_NULL(pdata->avdd))
			regulator_disable(pdata->avdd);

		if (!pdata->not_support_io_ldo) {
			sec_delay(4);
			if (!IS_ERR_OR_NULL(pdata->dvdd))
				regulator_disable(pdata->dvdd);
		}
	}

	pdata->power_enabled = on;

out:
	if (IS_ERR_OR_NULL(pdata->dvdd))
		snprintf(str_dvdd, sizeof(str_dvdd), "null");
	else
		snprintf(str_dvdd, sizeof(str_dvdd), "%s", regulator_is_enabled(pdata->dvdd) ? "on" : "off");

	if (IS_ERR_OR_NULL(pdata->avdd))
		snprintf(str_avdd, sizeof(str_avdd), "null");
	else
		snprintf(str_avdd, sizeof(str_avdd), "%s", regulator_is_enabled(pdata->avdd) ? "on" : "off");

	input_info(true, pdata->dev, "%s: %s: avdd:%s, dvdd:%s\n", __func__, on ? "on" : "off", str_avdd, str_dvdd);

	return ret;
}
EXPORT_SYMBOL(sec_input_power);

#if IS_ENABLED(CONFIG_VBUS_NOTIFIER) && !IS_ENABLED(CONFIG_SUPPORT_USB_MULTIPORT)
#if IS_ENABLED(CONFIG_USB_TYPEC_MANAGER_NOTIFIER)
static int sec_input_ccic_notification(struct notifier_block *nb,
	   unsigned long action, void *data)
{
	struct sec_ts_plat_data *pdata = container_of(nb, struct sec_ts_plat_data, ccic_nb);
	PD_NOTI_USB_STATUS_TYPEDEF usb_status = *(PD_NOTI_USB_STATUS_TYPEDEF *)data;

	if (pdata->dev == NULL) {
		pr_err("%s %s: dev is null\n", SECLOG, __func__);
		return 0;
	}

	if (usb_status.dest != PDIC_NOTIFY_DEV_USB)
		return 0;

	switch (usb_status.drp) {
	case USB_STATUS_NOTIFY_ATTACH_DFP:
		pdata->otg_flag = true;
		input_info(true, pdata->dev, "%s: otg_flag %d\n", __func__, pdata->otg_flag);
		break;
	case USB_STATUS_NOTIFY_DETACH:
		pdata->otg_flag = false;
		input_info(true, pdata->dev, "%s: otg_flag %d\n", __func__, pdata->otg_flag);
		break;
	default:
		break;
	}
	return 0;
}
#endif

int sec_input_vbus_notification(struct notifier_block *nb,
		unsigned long cmd, void *data)
{
	struct sec_ts_plat_data *pdata = container_of(nb, struct sec_ts_plat_data, vbus_nb);
	vbus_status_t vbus_type = *(vbus_status_t *) data;

	if (pdata->dev == NULL) {
		pr_err("%s %s: dev is null\n", SECLOG, __func__);
		return 0;
	}

	input_info(true, pdata->dev, "%s: cmd=%lu, vbus_type=%d, otg_flag:%d\n",
			__func__, cmd, vbus_type, pdata->otg_flag);

	if (atomic_read(&pdata->shutdown_called))
		return 0;

	switch (vbus_type) {
	case STATUS_VBUS_HIGH:
		if (!pdata->otg_flag)
			pdata->charger_flag = true;
		else
			return 0;
		break;
	case STATUS_VBUS_LOW:
		pdata->charger_flag = false;
		break;
	default:
		return 0;
	}

	queue_work(pdata->vbus_notifier_workqueue, &pdata->vbus_notifier_work);

	return 0;
}

void sec_input_vbus_notification_work(struct work_struct *work)
{
	struct sec_ts_plat_data *pdata = container_of(work, struct sec_ts_plat_data, vbus_notifier_work);
	int ret = 0;

	if (pdata->dev == NULL) {
		pr_err("%s %s: dev is null\n", SECLOG, __func__);
		return;
	}

	if (pdata->set_charger_mode == NULL) {
		input_err(true, pdata->dev, "%s: set_charger_mode function is not allocated\n", __func__);
		return;
	}

	if (atomic_read(&pdata->shutdown_called))
		return;

	input_info(true, pdata->dev, "%s: charger_flag:%d\n", __func__, pdata->charger_flag);

	mutex_lock(&pdata->enable_mutex);
	ret = pdata->set_charger_mode(pdata->dev, pdata->charger_flag);
	mutex_unlock(&pdata->enable_mutex);
	if (ret < 0) {
		input_info(true, pdata->dev, "%s: failed to set charger_flag\n", __func__);
		return;
	}
}
#endif

void sec_input_register_vbus_notifier(sec_input_platform_data *pdata)
{
	if (!pdata->support_vbus_notifier)
		return;

	input_info(true, pdata->dev, "%s\n", __func__);

	pdata->otg_flag = false;
	pdata->charger_flag = false;

#if IS_ENABLED(CONFIG_VBUS_NOTIFIER) && !IS_ENABLED(CONFIG_SUPPORT_USB_MULTIPORT)
#if IS_ENABLED(CONFIG_USB_TYPEC_MANAGER_NOTIFIER)
	manager_notifier_register(&pdata->ccic_nb, sec_input_ccic_notification,
			MANAGER_NOTIFY_PDIC_INITIAL);
	input_info(true, pdata->dev, "%s: register ccic notification\n", __func__);
#endif
	pdata->vbus_notifier_workqueue = create_singlethread_workqueue("sec_input_vbus_noti");
	SEC_INPUT_INIT_WORK(pdata->dev, &pdata->vbus_notifier_work, sec_input_vbus_notification_work);
	vbus_notifier_register(&pdata->vbus_nb, sec_input_vbus_notification, VBUS_NOTIFY_DEV_CHARGER);
	input_info(true, pdata->dev, "%s: register vbus notification\n", __func__);
#endif

	pdata->vbus_notifier_init_flag = true;
}
EXPORT_SYMBOL(sec_input_register_vbus_notifier);

void sec_input_unregister_vbus_notifier(sec_input_platform_data *pdata)
{
	if (!pdata->support_vbus_notifier)
		return;

	if (!pdata->vbus_notifier_init_flag) {
		input_info(true, pdata->dev, "%s: skip(%d)\n", __func__, pdata->vbus_notifier_init_flag);
		return;
	}

	input_info(true, pdata->dev, "%s\n", __func__);

#if IS_ENABLED(CONFIG_VBUS_NOTIFIER) && !IS_ENABLED(CONFIG_SUPPORT_USB_MULTIPORT)
#if IS_ENABLED(CONFIG_USB_TYPEC_MANAGER_NOTIFIER)
	manager_notifier_unregister(&pdata->ccic_nb);
#endif
	vbus_notifier_unregister(&pdata->vbus_nb);
	cancel_work_sync(&pdata->vbus_notifier_work);
	flush_workqueue(pdata->vbus_notifier_workqueue);
	destroy_workqueue(pdata->vbus_notifier_workqueue);
#endif
}
EXPORT_SYMBOL(sec_input_unregister_vbus_notifier);

int sec_input_enable_device(sec_input_platform_data *pdata)
{
	int retval;

	sec_input_utc_marker(pdata, __func__);

	retval = mutex_lock_interruptible(&pdata->enable_mutex);
	if (retval)
		return retval;

	if (pdata->enable)
		retval = pdata->enable(pdata->dev);

	mutex_unlock(&pdata->enable_mutex);
	return retval;
}
EXPORT_SYMBOL(sec_input_enable_device);

int sec_input_disable_device(sec_input_platform_data *pdata)
{
	int retval;

	sec_input_utc_marker(pdata, __func__);

	retval = mutex_lock_interruptible(&pdata->enable_mutex);
	if (retval)
		return retval;

	if (pdata->disable)
		retval = pdata->disable(pdata->dev);

	mutex_unlock(&pdata->enable_mutex);
	return 0;
}
EXPORT_SYMBOL(sec_input_disable_device);

void sec_input_utc_marker(sec_input_platform_data *pdata, const char *annotation)
{
	struct timespec64 ts;
	struct rtc_time tm;

	ktime_get_real_ts64(&ts);
	rtc_time64_to_tm(ts.tv_sec, &tm);
	input_info(true, pdata->dev, "%s %d-%02d-%02d %02d:%02d:%02d.%09lu UTC\n",
		annotation, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
		tm.tm_hour, tm.tm_min, tm.tm_sec, ts.tv_nsec);
}
EXPORT_SYMBOL(sec_input_utc_marker);

void sec_delay(unsigned int ms)
{
	if (!ms)
		return;
	if (ms < 20)
		usleep_range(ms * 1000, ms * 1000);
	else
		msleep(ms);
}
EXPORT_SYMBOL(sec_delay);

#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
static struct mutex input_log_mutex;
static struct mutex input_fail_hist_log_mutex;
static struct mutex input_raw_info_log_mutex;

void sec_input_log(bool mode, struct device *dev, char *fmt, ...)
{
	static char input_module_info_buf[INPUT_MODULE_INFO_BUF_SIZE];
	static char input_log_buf[INPUT_LOG_BUF_SIZE];
	va_list args;

	if (!mode)
		return;

	mutex_lock(&input_log_mutex);
	if (dev)
		snprintf(input_module_info_buf, INPUT_MODULE_INFO_BUF_SIZE, "%d:%s %s %s",
				current->pid, current->comm,
				dev_driver_string(dev), dev_name(dev));
	else
		snprintf(input_module_info_buf, INPUT_MODULE_INFO_BUF_SIZE, "%d:%s NULL",
				current->pid, current->comm);

	va_start(args, fmt);
	vsnprintf(input_log_buf, sizeof(input_log_buf), fmt, args);
	sec_input_debug_log_msg(input_module_info_buf, input_log_buf);
	va_end(args);
	mutex_unlock(&input_log_mutex);
}
EXPORT_SYMBOL(sec_input_log);

void sec_input_fail_hist_log(bool mode, struct device *dev, char *fmt, ...)
{
	static char input_module_info_buf[INPUT_MODULE_INFO_BUF_SIZE];
	static char input_log_buf[INPUT_LOG_BUF_SIZE];
	va_list args;

	if (!mode)
		return;

	mutex_lock(&input_fail_hist_log_mutex);
	if (dev)
		snprintf(input_module_info_buf, INPUT_MODULE_INFO_BUF_SIZE, "%d:%s %s %s",
				current->pid, current->comm,
				dev_driver_string(dev), dev_name(dev));
	else
		snprintf(input_module_info_buf, INPUT_MODULE_INFO_BUF_SIZE, "%d:%s NULL",
				current->pid, current->comm);

	va_start(args, fmt);
	vsnprintf(input_log_buf, sizeof(input_log_buf), fmt, args);
	sec_input_debug_log_msg(input_module_info_buf, input_log_buf);
	sec_input_debug_fail_hist(input_module_info_buf, input_log_buf);
	va_end(args);
	mutex_unlock(&input_fail_hist_log_mutex);
}
EXPORT_SYMBOL(sec_input_fail_hist_log);

void sec_input_raw_info_log(bool mode, struct device *dev, char *fmt, ...)
{
	static char input_module_info_buf[INPUT_MODULE_INFO_BUF_SIZE];
	static char input_log_buf[INPUT_LOG_BUF_SIZE];
	va_list args;

	if (!mode)
		return;

	mutex_lock(&input_raw_info_log_mutex);
	if (dev)
		snprintf(input_module_info_buf, sizeof(input_module_info_buf), "%s",
				dev_driver_string(dev));
	else
		snprintf(input_module_info_buf, sizeof(input_module_info_buf), "NULL");

	va_start(args, fmt);
	vsnprintf(input_log_buf, sizeof(input_log_buf), fmt, args);
	sec_input_debug_log_msg(input_module_info_buf, input_log_buf);
	sec_input_debug_raw_data_msg(get_id_of_dev(dev), input_module_info_buf, input_log_buf);
	va_end(args);
	mutex_unlock(&input_raw_info_log_mutex);
}
EXPORT_SYMBOL(sec_input_raw_info_log);

void sec_input_clear_raw_info_log(struct device *dev)
{
	sec_input_raw_data_clear(get_id_of_dev(dev));
}
EXPORT_SYMBOL(sec_input_clear_raw_info_log);
#endif

void *sec_input_alloc_platform_data(struct device *dev, enum input_device_type type)
{
	if (IS_ERR_OR_NULL(dev))
		return NULL;

	sec_input_platform_data *pdata = devm_kzalloc(dev, sizeof(sec_input_platform_data), GFP_KERNEL);

	if (IS_ERR_OR_NULL(pdata))
		return NULL;

	pdata->dev = dev;
	dev->platform_data = pdata;
	snprintf(pdata->sign, sizeof(pdata->sign), "%s", STR_PLATFORM_SIGNATURE);
	return (void *)pdata;
}
EXPORT_SYMBOL(sec_input_alloc_platform_data);

static int __init sec_input_init(void)
{
	int ret = 0;

	pr_info("%s %s: 2026: ++\n", SECLOG, __func__);

#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
	mutex_init(&input_log_mutex);
	mutex_init(&input_fail_hist_log_mutex);
	mutex_init(&input_raw_info_log_mutex);

	ret = sec_input_log_init();
	pr_info("%s %s: sec_input_log_init %d\n", SECLOG, __func__, ret);
#endif
#if IS_ENABLED(CONFIG_INPUT_SEC_SECURE_TOUCH)
	ret = sec_secure_touch_init();
	pr_info("%s %s: sec_secure_touch_init %d\n", SECLOG, __func__, ret);
#endif
#if IS_ENABLED(CONFIG_TOUCHSCREEN_DUMP_MODE)
	ret = sec_input_dumpkey_init();
	pr_info("%s %s: sec_input_dumpkey_init %d\n", SECLOG, __func__, ret);
#endif
	pr_info("%s %s --\n", SECLOG, __func__);
	return ret;
}

static void __exit sec_input_exit(void)
{
	pr_info("%s %s ++\n", SECLOG, __func__);
#if IS_ENABLED(CONFIG_INPUT_SEC_SECURE_TOUCH)
	sec_secure_touch_exit();
#endif
#if IS_ENABLED(CONFIG_TOUCHSCREEN_DUMP_MODE)
	sec_input_dumpkey_exit();
#endif
	pr_info("%s %s --\n", SECLOG, __func__);
}

module_init(sec_input_init);
module_exit(sec_input_exit);

MODULE_DESCRIPTION("Samsung input common functions");
MODULE_LICENSE("GPL");
