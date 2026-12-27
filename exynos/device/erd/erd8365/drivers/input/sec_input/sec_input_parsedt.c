// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2014 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "sec_input_common.h"
#include "sec_ts.h"

static char *lcd_id;
module_param(lcd_id, charp, 0444);

static char *lcd_id1;
module_param(lcd_id1, charp, 0444);

static int lpcharge;
module_param(lpcharge, int, 0444);

int sec_input_get_lpcharge_state(struct device *dev)
{
	input_err(true, dev, "%s: lpcharge: %d\n", __func__, lpcharge);
	return lpcharge;
}
EXPORT_SYMBOL(sec_input_get_lpcharge_state);

static void copy_firmware_name(sec_input_platform_data *pdata, const char *source, char **target)
{
	if (!source || strnlen(source, INPUT_FW_NAME_SIZE) == 0) {
		input_err(true, pdata->dev, "%s: source name is wrong\n", __func__);
		return;
	}

	if (!*target)
		*target = devm_kzalloc(pdata->dev, INPUT_FW_NAME_SIZE, GFP_KERNEL);
	if (*target)
		snprintf(*target, INPUT_FW_NAME_SIZE, "%s", source);
	input_info(true, pdata->dev, "%s: %s\n", __func__, *target);
}

static void get_firmware_name_by_index(sec_input_platform_data *pdata, int index)
{
	struct device_node *np = pdata->dev->of_node;
	const char *fw_name, *fw_name_mp;

	if (of_property_read_string_index(np, "sec,firmware_name", index, &fw_name) == 0)
		copy_firmware_name(pdata, fw_name, &pdata->firmware_name);

	if (of_property_read_string_index(np, "sec,firmware_name_mp", index, &fw_name_mp) == 0)
		copy_firmware_name(pdata, fw_name_mp, &pdata->firmware_name_mp);
}

int sec_input_refresh_firmware_name(sec_input_platform_data *pdata)
{
	struct device *dev = pdata->dev;
	struct device_node *np = dev->of_node;
	int count = 0, index;
	int lcd_type = 0;
	int lcd_id_num;
	u32 *lcd_id_t;
	u32 lcd_id_mask;

	lcd_type = sec_input_get_lcd_id(pdata);
	if (lcd_type < 0) {
		input_err(true, dev, "%s: lcd is not attached\n", __func__);
		if (!pdata->chip_on_board)
			return -ENODEV;
	}

	count = of_property_count_strings(np, "sec,firmware_name");
	if (count <= 0) {
		input_info(true, dev, "%s: firmware_name not found\n", __func__);
		return 0;
	}

	lcd_id_num = of_property_count_u32_elems(np, "sec,select_lcdid");
	if ((lcd_id_num != count) || (lcd_id_num <= 0)) {
		get_firmware_name_by_index(pdata, 0);
		return 0;
	}

	lcd_id_t = kcalloc(lcd_id_num, sizeof(u32), GFP_KERNEL);
	if  (!lcd_id_t)
		return -ENOMEM;

	of_property_read_u32_array(np, "sec,select_lcdid", lcd_id_t, lcd_id_num);

	if (of_property_read_u32(np, "sec,lcdid_mask", &lcd_id_mask) < 0)
		lcd_id_mask = 0xFFFFFF;
	input_info(true, dev, "%s: lcd_id_mask: 0x%06X\n", __func__, lcd_id_mask);

	for (index = 0; index < lcd_id_num; index++) {
		if ((lcd_id_t[index] & lcd_id_mask) == (lcd_type & lcd_id_mask)) {
			input_info(true, dev, "%s: found matching lcd_id: 0x%06X, index %d\n", __func__, lcd_id_t[index], index);
			break;
		}
	}
	kfree(lcd_id_t);

	if (index == lcd_id_num) {
		input_info(true, dev, "%s: matching lcd_id is not found. use last firmware\n", __func__);
		index--;
	}

	pdata->panel_index = index;
	get_firmware_name_by_index(pdata, index);

	return 0;
}
EXPORT_SYMBOL(sec_input_refresh_firmware_name);

static void support_feature_parse_dt(sec_input_platform_data *pdata)
{
	struct device *dev = pdata->dev;
	struct device_node *np = dev->of_node;

	pdata->regulator_boot_on = of_property_read_bool(np, "sec,regulator_boot_on");
	pdata->support_dex = of_property_read_bool(np, "support_dex_mode");
	pdata->support_fod = of_property_read_bool(np, "support_fod");
	pdata->support_fod_lp_mode = of_property_read_bool(np, "support_fod_lp_mode");
	pdata->support_fod_control = of_property_read_bool(np, "support_fod_control");
	pdata->enable_settings_aot = of_property_read_bool(np, "enable_settings_aot");
	pdata->support_refresh_rate_mode = of_property_read_bool(np, "support_refresh_rate_mode");
	pdata->support_vrr = of_property_read_bool(np, "support_vrr");
	pdata->support_ear_detect = of_property_read_bool(np, "support_ear_detect_mode");
	pdata->support_open_short_test = of_property_read_bool(np, "support_open_short_test");
	pdata->support_mis_calibration_test = of_property_read_bool(np, "support_mis_calibration_test");
	pdata->support_wireless_tx = of_property_read_bool(np, "support_wireless_tx");
	pdata->support_input_monitor = of_property_read_bool(np, "support_input_monitor");
	pdata->support_vbus_notifier = of_property_read_bool(np, "support_vbus_notifier");
	pdata->support_always_on = of_property_read_bool(np, "support_always_on");
	pdata->rawdata.use_self_data = of_property_read_bool(np, "sec,support_self_rawdata");
	pdata->support_touchscreen_lid_switch = of_property_read_bool(np, "sec,support_touchscreen_lid_switch");
	pdata->support_particle_detection = of_property_read_bool(np, "sec,support_particle_detection");
	pdata->support_lightsensor_detect = of_property_read_bool(np, "support_lightsensor_detect");

	pdata->prox_lp_scan_enabled = of_property_read_bool(np, "sec,prox_lp_scan_enabled");
	input_info(true, dev, "%s: Prox LP Scan enabled %s\n",
				__func__, pdata->prox_lp_scan_enabled ? "ON" : "OFF");

	pdata->enable_sysinput_enabled = of_property_read_bool(np, "sec,enable_sysinput_enabled");
	input_info(true, dev, "%s: Sysinput enabled %s\n",
				__func__, pdata->enable_sysinput_enabled ? "ON" : "OFF");

	pdata->rawdata.support = of_property_read_bool(np, "sec,support_rawdata");
	input_info(true, dev, "%s: report rawdata %s\n",
				__func__, pdata->rawdata.support ? "ON" : "OFF");
	pdata->rawdata.support_aivf = of_property_read_bool(np, "sec,support_rawdata_motion_aivf");
	input_info(true, dev, "%s: motion aivf %s\n",
				__func__, pdata->rawdata.support_aivf ? "ON" : "OFF");
	pdata->rawdata.support_palm = of_property_read_bool(np, "sec,support_rawdata_motion_palm");
	input_info(true, dev, "%s: motion palm %s\n",
				__func__, pdata->rawdata.support_palm ? "ON" : "OFF");
	pdata->rawdata.support_apd = of_property_read_bool(np, "sec,support_rawdata_pocket_detect");
	input_info(true, dev, "%s: pocket detect %s\n",
				__func__, pdata->rawdata.support_apd ? "ON" : "OFF");
	pdata->rawdata.support_awd = of_property_read_bool(np, "sec,support_rawdata_awd");
	input_info(true, dev, "%s: awd %s\n",
				__func__, pdata->rawdata.support_awd ? "ON" : "OFF");

	if (of_property_read_u32(np, "sec,dev_extra_event_buffer", &pdata->dev_extra_event_buffer) < 0)
		pdata->dev_extra_event_buffer = 0;

	input_info(true, dev, "dex:%d, max(%d/%d), FOD:%d, AOT:%d, ED:%d, FLM:%d, COB:%d\n",
			pdata->support_dex, pdata->ic_info.max_x, pdata->ic_info.max_y,
			pdata->support_fod, pdata->enable_settings_aot,
			pdata->support_ear_detect, pdata->support_fod_lp_mode, pdata->chip_on_board);
	input_info(true, dev, "support_vbus_notifier:%d support_always_on:%d extra_buffer:%d\n",
			pdata->support_vbus_notifier, pdata->support_always_on, pdata->dev_extra_event_buffer);
	input_info(true, dev, "lid_switch:%d foreign_object_detection:%d\n",
			pdata->support_touchscreen_lid_switch, pdata->support_particle_detection);
}

/*
 * usage of sec,bitmask_unload
 *	bitmask[0]		: masking bit
 *	bitmask[1],[2]...	: target bit (max 9)
 * ie)	sec,bitmask_unload = <0x00FF00 0x008100 0x008200>;
 *	-> unload lcd id XX81XX, XX82XX
 */
#define LCD_UNLOAD_TYPE_MIN 2
#define LCD_UNLOAD_TYPE_MAX 10
static int check_lcd_unload(sec_input_platform_data *pdata, int lcd_type)
{
	struct device *dev = pdata->dev;
	struct device_node *np = dev->of_node;
	u32 lcd_bitmask[LCD_UNLOAD_TYPE_MAX] = { 0 };
	int count, i;

	if (lcd_type <= 0)
		return 0;

	count = of_property_count_u32_elems(np, "sec,bitmask_unload");
	if (count < LCD_UNLOAD_TYPE_MIN || count > LCD_UNLOAD_TYPE_MAX)
		return 0;

	if (of_property_read_u32_array(np, "sec,bitmask_unload", lcd_bitmask, count) < 0)
		return 0;

	input_info(true, dev, "%s: bitmask_unload: 0x%06X, check %d type\n",
			__func__, lcd_bitmask[0], count - 1);
	for (i = 1; i < count; i++) {
		if ((lcd_type & lcd_bitmask[0]) == (lcd_bitmask[i] & lcd_bitmask[0])) {
			input_err(true, dev,
					"%s: do not load lcdtype:0x%06X masked:0x%06X\n",
					__func__, lcd_type, lcd_bitmask[i]);
			return -ENODEV;
		}
	}
	return 0;
}

static int get_single_regulator(sec_input_platform_data *pdata, enum sec_input_regulator_type vdd_type)
{
	struct device *dev = pdata->dev;
	struct device_node *np = dev->of_node;
	struct regulator **regulator_ptr;
	const char *name, *default_name, *custom_name_property;
	int voltage;
	bool use_custom_name = true;

	switch (vdd_type) {
	case REGULATOR_TYPE_DVDD:
		custom_name_property = "sec,dvdd_name";
		default_name = SEC_INPUT_DEFAULT_DVDD_NAME;
		regulator_ptr = &pdata->dvdd;
		break;
	case REGULATOR_TYPE_AVDD:
		custom_name_property = "sec,avdd_name";
		default_name = SEC_INPUT_DEFAULT_AVDD_NAME;
		regulator_ptr = &pdata->avdd;
		break;
	default:
		input_err(true, dev, "%s: not supported type %d\n", __func__, vdd_type);
		return -EINVAL;
	}

	if (of_property_read_string(np, custom_name_property, &name) < 0) {
		name = default_name;
		use_custom_name = false;
	}

	*regulator_ptr = devm_regulator_get(dev, name);
	if (IS_ERR_OR_NULL(*regulator_ptr)) {
		input_err(true, dev, "%s: Failed to get %s regulator\n", __func__, name);
		return -EPROBE_DEFER;
	}
	input_info(true, dev, "%s: get %s\n", __func__, name);

	voltage = regulator_get_voltage(*regulator_ptr);
	if (voltage < 0 && use_custom_name) {
		input_err(true, dev, "%s: %s maybe dummy-regulator: %d\n", __func__, name, voltage);
		return -EPROBE_DEFER;
	}
	input_info(true, dev, "%s: voltage of %s: %d\n", __func__, name, voltage);

	return 0;
}

static int get_regulators(sec_input_platform_data *pdata)
{
	struct device *dev = pdata->dev;
	struct device_node *np = dev->of_node;
	int ret;

	pdata->not_support_vdd = of_property_read_bool(np, "not_support_vdd");
	if (pdata->not_support_vdd)
		return 0;

	pdata->not_support_io_ldo = of_property_read_bool(np, "not_support_io_ldo");
	if (!pdata->not_support_io_ldo) {
		ret = get_single_regulator(pdata, REGULATOR_TYPE_DVDD);
		if (ret < 0)
			return ret;
	}

	return get_single_regulator(pdata, REGULATOR_TYPE_AVDD);
}

int sec_input_parse_dt(sec_input_platform_data *pdata)
{
	struct device_node *np;
	struct device *dev;
	u32 coords[2];
	int ret = 0;
	u32 px_zone[3] = { 0 };
	int lcd_type = 0;

	if (IS_ERR_OR_NULL(pdata)) {
		input_err(true, NULL, "%s: platform_data is null\n", __func__);
		return -ENODEV;
	}
	dev = pdata->dev;
	np = dev->of_node;

	pdata->probe_time = -1;
	pdata->enable_time = -1;

	pdata->chip_on_board = of_property_read_bool(np, "chip_on_board");

	lcd_type = sec_input_get_lcd_id(pdata);
	if (lcd_type < 0) {
		input_err(true, dev, "%s: lcd is not attached\n", __func__);
		if (!pdata->chip_on_board)
			return -ENODEV;
	}

	ret = check_lcd_unload(pdata, lcd_type);
	if (ret < 0)
		return ret;

	ret = get_regulators(pdata);
	if (ret < 0)
		return ret;

	mutex_init(&pdata->irq_lock);

	pdata->irq_gpio = of_get_named_gpio(np, "sec,irq_gpio", 0);
	if (gpio_is_valid(pdata->irq_gpio)) {
		char label[15] = { 0 };

		snprintf(label, sizeof(label), "sec,%s", dev_driver_string(dev));
		ret = devm_gpio_request_one(dev, pdata->irq_gpio, GPIOF_IN, label);
		if (ret) {
			input_err(true, dev, "%s: Unable to request %s [%d]\n", __func__, label, pdata->irq_gpio);
			return -EINVAL;
		}
		input_info(true, dev, "%s: irq gpio requested. %s [%d]\n", __func__, label, pdata->irq_gpio);
		pdata->irq = gpio_to_irq(pdata->irq_gpio);
	} else {
		input_err(true, dev, "%s: Failed to get irq gpio\n", __func__);
		return -EINVAL;
	}

	pdata->gpio_spi_cs = of_get_named_gpio(np, "sec,gpio_spi_cs", 0);
	if (gpio_is_valid(pdata->gpio_spi_cs)) {
#if (KERNEL_VERSION(6, 16, 0) <= LINUX_VERSION_CODE)
		ret = gpio_request(pdata->gpio_spi_cs, "tsp,gpio_spi_cs");
#else
		ret = devm_gpio_request(dev, pdata->gpio_spi_cs, "tsp,gpio_spi_cs");
#endif
		input_info(true, dev, "%s: gpio_spi_cs: %d, ret: %d\n", __func__, pdata->gpio_spi_cs, ret);
	}

	pdata->gpio_reset = of_get_named_gpio(np, "sec,gpio_reset", 0);
	if (gpio_is_valid(pdata->gpio_reset)) {
#if (KERNEL_VERSION(6, 16, 0) <= LINUX_VERSION_CODE)
		ret = gpio_request(pdata->gpio_reset, "tsp,gpio_reset");
#else
		ret = devm_gpio_request(dev, pdata->gpio_reset, "tsp,gpio_reset");
#endif
		input_info(true, dev, "%s: gpio_reset: %d, ret: %d\n", __func__, pdata->gpio_reset, ret);
	}

	if (of_property_read_u32(np, "sec,i2c-burstmax", &pdata->i2c_burstmax)) {
		input_dbg(false, dev, "%s: Failed to get i2c_burstmax property\n", __func__);
		pdata->i2c_burstmax = 0xffff;
	}

	if (of_property_read_u32_array(np, "sec,max_coords", coords, 2)) {
		input_err(true, dev, "%s: Failed to get max_coords property\n", __func__);
		return -EINVAL;
	}
	pdata->ic_info.max_x = coords[0] - 1;
	pdata->ic_info.max_y = coords[1] - 1;

	if (of_property_read_u32(np, "sec,bringup", &pdata->bringup) < 0)
		pdata->bringup = BRINGUP_NONE;

	if (of_property_read_u32(np, "sec,custom_rawdata", &pdata->rawdata.custom_size) < 0)
		pdata->rawdata.custom_size = 0;

	ret = sec_input_refresh_firmware_name(pdata);
	if (ret < 0)
		return ret;

	if (!pdata->firmware_name)
		pdata->bringup = BRINGUP_SKIP_FW_UPDATE;
	else if (strlen(pdata->firmware_name) == 0)
		pdata->bringup = BRINGUP_SKIP_FW_UPDATE;

	if (pdata->bringup == 4)
		pdata->bringup = BRINGUP_FW_UPDATE_WHEN_VERSION_MISMATCH;

	if (of_property_read_u32_array(np, "sec,area-size", px_zone, 3)) {
		input_info(true, dev, "Failed to get zone's size\n");
		pdata->area_indicator = 48;
		pdata->area_navigation = 96;
		pdata->area_edge = 60;
	} else {
		pdata->area_indicator = px_zone[0];
		pdata->area_navigation = px_zone[1];
		pdata->area_edge = px_zone[2];
	}
	input_info(true, dev, "%s : zone's size - indicator:%d, navigation:%d, edge:%d\n",
		__func__, pdata->area_indicator, pdata->area_navigation, pdata->area_edge);

#if IS_ENABLED(CONFIG_INPUT_SEC_SECURE_TOUCH)
	if (of_property_read_u32(np, "sec,ss_touch_num", &pdata->ss_touch_num) < 0) {
		pdata->ss_touch_num = 0;
		input_err(true, dev, "%s: ss_touch_num is not defined\n", __func__);
	} else {
		input_info(true, dev, "%s: ss_touch_num:%d\n", __func__, pdata->ss_touch_num);
	}
#endif
	input_info(true, dev, "%s: i2c buffer limit: %d, lcd_id:%06X, bringup:%d,\n",
		__func__, pdata->i2c_burstmax, lcd_type, pdata->bringup);

	pdata->irq_workqueue = create_singlethread_workqueue("sec_input_irq_wq");
	if (!IS_ERR_OR_NULL(pdata->irq_workqueue)) {
		SEC_INPUT_INIT_WORK(dev, &pdata->irq_work, sec_input_handler_wait_resume_work);
		input_info(true, dev, "%s: set sec_input_handler_wait_resume_work\n", __func__);
	} else {
		input_err(true, dev, "%s: failed to create irq_workqueue, err: %ld\n",
				__func__, PTR_ERR(pdata->irq_workqueue));
	}

	pdata->work_queue_probe_enabled = of_property_read_bool(np, "work_queue_probe_enabled");
	if (pdata->work_queue_probe_enabled) {
		pdata->probe_workqueue = create_singlethread_workqueue("sec_ts_probe_wq");
		if (!IS_ERR_OR_NULL(pdata->probe_workqueue)) {
			SEC_INPUT_INIT_WORK(dev, &pdata->probe_work, sec_input_probe_work);
			input_info(true, dev, "%s: set sec_input_probe_work\n", __func__);
		} else {
			pdata->work_queue_probe_enabled = false;
			input_err(true, dev, "%s: failed to create probe_work, err: %ld enabled:%s\n",
					__func__, PTR_ERR(pdata->probe_workqueue),
					pdata->work_queue_probe_enabled ? "ON" : "OFF");
		}
	}

	if (of_property_read_u32(np, "sec,probe_queue_delay", &pdata->work_queue_probe_delay)) {
		input_dbg(false, dev, "%s: Failed to get work_queue_probe_delay property\n", __func__);
		pdata->work_queue_probe_delay = 0;
	}


	support_feature_parse_dt(pdata);

	return 0;
}
EXPORT_SYMBOL(sec_input_parse_dt);

int sec_input_get_lcd_id(sec_input_platform_data *pdata)
{
#if !IS_ENABLED(CONFIG_SMCDSD_PANEL)
	int lcdtype = 0;
#endif
#if IS_ENABLED(CONFIG_EXYNOS_DPU30) || IS_ENABLED(CONFIG_MCD_PANEL) || IS_ENABLED(CONFIG_USDM_PANEL)
	int connected;
#endif
	int lcd_id_param = 0;
	int dev_id;
	struct device *dev = pdata->dev;

	dev_id = sec_ts_fold_parse_dt(dev);

#if IS_ENABLED(CONFIG_DISPLAY_SAMSUNG)
	if (dev_id == FOLD_ID_SUB)
		lcdtype = get_lcd_attached_secondary("GET");
	else
		lcdtype = get_lcd_attached("GET");
	if (lcdtype == 0xFFFFFF) {
		input_err(true, dev, "%s: get_lcd_attached: lcd is not attached\n", __func__);
		return -ENODEV;
	}
	input_info(true, dev, "%s: get_lcd_attached: 0x%06X\n", __func__, lcdtype);
#endif

#if IS_ENABLED(CONFIG_EXYNOS_DPU30) || IS_ENABLED(CONFIG_MCD_PANEL) || IS_ENABLED(CONFIG_USDM_PANEL)
	if (dev_id == FOLD_ID_SUB)
		connected = get_lcd_info("connected1");
	else
		connected = get_lcd_info("connected");
	if (connected < 0) {
		input_err(true, dev, "%s: get_lcd_info: Failed to get lcd connected\n", __func__);
		return -EINVAL;
	}

	if (!connected) {
		input_err(true, dev, "%s: get_lcd_info: lcd is disconnected\n", __func__);
		return -ENODEV;
	}

	if (dev_id == FOLD_ID_SUB)
		lcdtype = get_lcd_info("id1");
	else
		lcdtype = get_lcd_info("id");
	if (lcdtype < 0) {
		input_err(true, dev, "%s: get_lcd_info: Failed to get id\n", __func__);
		return -EINVAL;
	}
	input_info(true, dev, "%s: get_lcd_info: 0x%06X\n", __func__, lcdtype);
#endif
#if IS_ENABLED(CONFIG_SMCDSD_PANEL)
	if (!lcdtype) {
		input_err(true, dev, "%s: SMCDSD_PANEL: lcd is disconnected\n", __func__);
		return -ENODEV;
	}
	input_info(true, dev, "%s: SMCDSD_PANEL: 0x%06X\n", __func__, lcdtype);
#endif

	if (dev_id == FOLD_ID_SUB)
		lcd_id_param = sec_input_lcd_parse_panel_id(lcd_id1);
	else
		lcd_id_param = sec_input_lcd_parse_panel_id(lcd_id);

	if (lcdtype <= 0 && lcd_id_param != 0) {
		lcdtype = lcd_id_param;
		if (lcdtype == 0xFFFFFF) {
			input_err(true, dev, "%s: module_param: lcd is not attached\n", __func__);
			return -ENODEV;
		}
		input_info(true, dev, "%s: module_param: 0x%06X\n", __func__, lcdtype);
	}

	return lcdtype;
}
EXPORT_SYMBOL(sec_input_get_lcd_id);

int sec_ts_fold_parse_dt(struct device *dev)
{
	struct device_node *np = dev->of_node;
	int fold_id;

	if (!np)
		return 0;

	if (of_property_read_u32(np, "sec,fold_id", &fold_id) < 0)
		fold_id = FOLD_ID_NONE;

	input_info(true, dev, "%s: fold_id:%d, foldable %s\n",
			__func__, fold_id, GET_FOLD_NAME(fold_id));

	return fold_id;
}

int sec_input_lcd_parse_panel_id(char *panel_id)
{
	char *pt;
	int lcd_id_p = 0;

	if (IS_ERR_OR_NULL(panel_id))
		return lcd_id_p;

	for (pt = panel_id; *pt != 0; pt++)  {
		lcd_id_p <<= 4;
		switch (*pt) {
		case '0' ... '9':
			lcd_id_p += *pt - '0';
			break;
		case 'a' ... 'f':
			lcd_id_p += 10 + *pt - 'a';
			break;
		case 'A' ... 'F':
			lcd_id_p += 10 + *pt - 'A';
			break;
		}
	}
	return lcd_id_p;
}

MODULE_DESCRIPTION("Samsung input common parse dt");
MODULE_LICENSE("GPL");
