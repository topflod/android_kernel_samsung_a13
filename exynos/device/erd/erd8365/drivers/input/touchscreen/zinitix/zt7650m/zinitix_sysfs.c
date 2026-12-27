// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include "zinitix_sysfs.h"
#include "zinitix_dev.h"

int zt_hw_param_show(struct device *dev, char *buf, size_t count)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);
	char buff[SEC_INPUT_HW_PARAM_SIZE];
	char tbuff[SEC_CMD_STR_LEN];
	char mdev[SEC_CMD_STR_LEN];

	if (IS_ERR_OR_NULL(ts)) {
		input_err(true, NULL, "%s: zt_ts_info is null\n", __func__);
		return 0;
	}

	memset(mdev, 0x00, sizeof(mdev));
	snprintf(mdev, sizeof(mdev), "%s", "");

	memset(buff, 0x00, sizeof(buff));
	/* module_id */
	memset(tbuff, 0x00, sizeof(tbuff));

#ifdef TCLM_CONCEPT
	snprintf(tbuff, sizeof(tbuff), ",\"TMOD%s\":\"ZI%02X%02x%c%01X%04X\"",
		mdev, ts->cap_info.reg_data_version, ts->test_result.data[0],
		ts->tdata->tclm_string[ts->tdata->nvdata.cal_position].s_name,
		ts->tdata->nvdata.cal_count & 0xF, ts->tdata->nvdata.tune_fix_ver);
#else
	snprintf(tbuff, sizeof(tbuff), ",\"TMOD%s\":\"ZI%02X\"", mdev, ts->cap_info.reg_data_version);
#endif
	strlcat(buff, tbuff, sizeof(buff));

	/* vendor_id */
	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), ",\"TVEN%s\":\"%s\"", mdev, ts->plat_data->ic_info.name);
	strlcat(buff, tbuff, sizeof(buff));

	input_info(true, &ts->client->dev, "%s: %s\n", __func__, buff);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}

int zt_get_lp_dump(struct device *dev, char *buf, size_t count)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);

	u8 sponge_data[10] = {0, };
	u16 current_index;
	u8 dump_format, dump_num;
	u16 dump_start, dump_end;
	u16 debug = 0;
	int i;

	if (ts->work_state == ESD_TIMER) {
		input_err(true, &ts->client->dev, "%s: Reset is ongoing!\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "Reset is ongoing");
	}

	zt_ts_esd_timer_stop(ts);
	sec_input_irq_disable(ts->plat_data);
	mutex_lock(&ts->work_lock);

	ts->work_state = RAW_DATA;

	zt_ts_read_from_sponge(ts, ZT_SPONGE_DUMP_FORMAT, (u8 *)sponge_data, 4);

	read_data(ts->client, ZT_REG_DEBUG19, (u8 *)&debug, 2);
	input_info(true, &ts->client->dev, "%s: debug[0x%04X]\n", __func__, debug);

	read_data(ts->client, ZT_CHECKSUM_RESULT, (u8 *)&debug, 2);
	input_info(true, &ts->client->dev, "%s: crc[0x%04X]\n", __func__, debug);

	dump_format = sponge_data[0];
	dump_num = sponge_data[1];
	dump_start = ZT_SPONGE_DUMP_START;
	dump_end = dump_start + (dump_format * (dump_num - 1));

	current_index = (sponge_data[3] & 0xFF) << 8 | (sponge_data[2] & 0xFF);
	if (current_index > dump_end || current_index < dump_start) {
		input_err(true, &ts->client->dev,
				"Failed to Sponge LP log %d\n", current_index);
		snprintf(buf, SEC_CMD_BUF_SIZE,
				"NG, Failed to Sponge LP log, current_index=%d",
				current_index);
		goto out;
	}

	input_info(true, &ts->client->dev, "%s: DEBUG format=%d, num=%d, start=%d, end=%d, current_index=%d\n",
				__func__, dump_format, dump_num, dump_start, dump_end, current_index);

	if (dump_num != 70 || dump_start != 244 || dump_end != 934) {
		input_err(true, &ts->client->dev, "wrong data. skipped\n");
		goto out;
	}

	for (i = dump_num - 1 ; i >= 0 ; i--) {
		u16 data0, data1, data2, data3, data4;
		char buff[30] = {0, };
		u16 sponge_addr;

		if (current_index < (dump_format * i))
			sponge_addr = (dump_format * dump_num) + current_index - (dump_format * i);
		else
			sponge_addr = current_index - (dump_format * i);

		if (sponge_addr < dump_start)
			sponge_addr += (dump_format * dump_num);

		zt_ts_read_from_sponge(ts, sponge_addr, (u8 *)sponge_data, dump_format);

		data0 = (sponge_data[1] & 0xFF) << 8 | (sponge_data[0] & 0xFF);
		data1 = (sponge_data[3] & 0xFF) << 8 | (sponge_data[2] & 0xFF);
		data2 = (sponge_data[5] & 0xFF) << 8 | (sponge_data[4] & 0xFF);
		data3 = (sponge_data[7] & 0xFF) << 8 | (sponge_data[6] & 0xFF);
		data4 = (sponge_data[9] & 0xFF) << 8 | (sponge_data[8] & 0xFF);

		if (data0 || data1 || data2 || data3 || data4) {
			if (dump_format == 10) {
				snprintf(buff, sizeof(buff),
						"%d: %04x%04x%04x%04x%04x\n",
						sponge_addr, data0, data1, data2, data3, data4);
			} else {
				snprintf(buff, sizeof(buff),
						"%d: %04x%04x%04x%04x\n",
						sponge_addr, data0, data1, data2, data3);
			}
			strlcat(buf, buff, PAGE_SIZE);
		}
	}

out:
	ts->work_state = NOTHING;
	mutex_unlock(&ts->work_lock);
	sec_input_irq_enable(ts->plat_data);
	zt_ts_esd_timer_start(ts);

	return strlen(buf);
}

int zt_sensitivity_mode_show(struct device *dev, char *buf, size_t count)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);
	s16 i, value[TOUCH_SENTIVITY_MEASUREMENT_COUNT];
	char buff[SEC_CMD_STR_LEN] = { 0 };

	for (i = 0; i < TOUCH_SENTIVITY_MEASUREMENT_COUNT; i++)
		value[i] = ts->sensitivity_data[i];

	input_info(true, &ts->client->dev, "%s: sensitivity mode,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", __func__,
			value[0], value[1], value[2], value[3], value[4], value[5], value[6], value[7], value[8]);

	snprintf(buff, sizeof(buff), "%d,%d,%d,%d,%d,%d,%d,%d,%d",
			value[0], value[1], value[2], value[3], value[4], value[5], value[6], value[7], value[8]);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}

int zt_sensitivity_mode_store(struct device *dev, const char *buf, size_t count, int value)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);

	zt_ts_esd_timer_stop(ts);

	if (value == 1) {
		zt_ts_set_touchmode(ts, TOUCH_SENTIVITY_MEASUREMENT_MODE);
		input_info(true, &ts->client->dev, "%s: enable end\n", __func__);
	} else {
		zt_ts_set_touchmode(ts, TOUCH_POINT_MODE);
		input_info(true, &ts->client->dev, "%s: disable end\n", __func__);
	}

	zt_ts_esd_timer_start(ts);

	return count;
}

int zt_fod_pos_show(struct device *dev, char *buf, size_t count)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);
	int ret = 0;

	if (!ts->fod_with_finger_packet)
		ret = zt_ts_read_from_sponge(ts, ZT_SPONGE_FOD_POSITION,
						ts->plat_data->fod_data.vi_data, ts->plat_data->fod_data.vi_size);

	return ret;
}

int zt_virtual_prox_show(struct device *dev, char *buf, size_t count)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);

	input_info(true, &ts->client->dev, "%s: %d\n", __func__, ts->hover_event);

	return ts->hover_event != 3 ? 0 : 3;
}

int zt_virtual_prox_store(struct device *dev, const char *buf, size_t count, int value)
{
	struct zt_ts_info *ts = (struct zt_ts_info *)dev_get_drvdata(dev);

	if (ts->plat_data->mode.type.ear_detect == 3) {
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT, true);
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT_MUTUAL, false);
	} else if (ts->plat_data->mode.type.ear_detect == 1) {
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT, false);
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT_MUTUAL, true);
	} else {
		ts->hover_event = 0;
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT, false);
		zt_ts_set_optional_mode(ts, DEF_OPTIONAL_MODE_EAR_DETECT_MUTUAL, false);
	}

	return count;
}

#if !defined(CONFIG_SAMSUNG_PRODUCT_SHIP)
static u16 ts_get_touch_reg(u16 addr)
{
	int ret = 1;
	u16 reg_value;

	disable_irq(misc_info->irq);

	mutex_lock(&misc_info->work_lock);
	if (misc_info->work_state != NOTHING) {
		input_info(true, &misc_info->client->dev, "other process occupied.. (%d)\n",
				misc_info->work_state);
		enable_irq(misc_info->irq);
		mutex_unlock(&misc_info->work_lock);
		return -1;
	}
	misc_info->work_state = SET_MODE;

	write_reg(misc_info->client, 0x0A, 0x0A);
	usleep_range(20 * 1000, 20 * 1000);
	write_reg(misc_info->client, 0x0A, 0x0A);

	ret = read_data(misc_info->client, addr, (u8 *)&reg_value, 2);
	if (ret < 0)
		input_err(true, &misc_info->client->dev, "%s: fail read touch reg\n", __func__);

	misc_info->work_state = NOTHING;
	enable_irq(misc_info->irq);
	mutex_unlock(&misc_info->work_lock);

	return reg_value;
}

static void ts_set_touch_reg(u16 addr, u16 value)
{
	disable_irq(misc_info->irq);

	mutex_lock(&misc_info->work_lock);
	if (misc_info->work_state != NOTHING) {
		input_info(true, &misc_info->client->dev, "other process occupied.. (%d)\n",
				misc_info->work_state);
		enable_irq(misc_info->irq);
		mutex_unlock(&misc_info->work_lock);
		return;
	}
	misc_info->work_state = SET_MODE;

	write_reg(misc_info->client, 0x0A, 0x0A);
	usleep_range(20 * 1000, 20 * 1000);
	write_reg(misc_info->client, 0x0A, 0x0A);

	if (write_reg(misc_info->client, addr, value) != I2C_SUCCESS)
		input_err(true, &misc_info->client->dev, "%s: fail write touch reg\n", __func__);

	misc_info->work_state = NOTHING;
	enable_irq(misc_info->irq);
	mutex_unlock(&misc_info->work_lock);
}

static ssize_t read_reg_data_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct sec_ts_plat_data *plat_data = dev_get_drvdata(dev);
	struct zt_ts_info *ts = dev_get_drvdata(plat_data->dev);

	input_info(true, &ts->client->dev, "%s: 0x%x\n", __func__,
			ts->store_reg_data);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "0x%x", ts->store_reg_data);
}

static ssize_t read_reg_data_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t size)
{
	struct sec_ts_plat_data *plat_data = dev_get_drvdata(dev);
	struct zt_ts_info *ts = dev_get_drvdata(plat_data->dev);
	u32 buff[2] = {0, }; //addr, size
	int ret;

	ret = sscanf(buf, "0x%x,0x%x", &buff[0], &buff[1]);
	if (ret != 2) {
		input_err(true, &ts->client->dev,
				"%s: failed read params[0x%x]\n", __func__, ret);
		return -EINVAL;
	}

	if (buff[1] != 1 && buff[1] != 2) {
		input_err(true, &ts->client->dev,
				"%s: incorrect byte length [0x%x]\n", __func__, buff[1]);
		return -EINVAL;
	}

	ts->store_reg_data = ts_get_touch_reg((u16)buff[0]);

	if (buff[1] == 1)
		ts->store_reg_data = ts->store_reg_data & 0x00FF;

	input_info(true, &ts->client->dev,
			"%s: read touch reg [addr:0x%x][data:0x%x]\n",
			__func__, buff[0], ts->store_reg_data);

	return size;
}

static ssize_t write_reg_data_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t size)
{
	struct sec_ts_plat_data *plat_data = dev_get_drvdata(dev);
	struct zt_ts_info *ts = dev_get_drvdata(plat_data->dev);
	int buff[3];
	int ret;

	ret = sscanf(buf, "0x%x,0x%x,0x%x", &buff[0], &buff[1], &buff[2]);
	if (ret != 3) {
		input_err(true, &ts->client->dev,
				"%s: failed read params[0x%x]\n", __func__, ret);
		return -EINVAL;
	}

	if (buff[1] != 1 && buff[1] != 2) {
		input_err(true, &ts->client->dev,
				"%s: incorrect byte length [0x%x]\n", __func__, buff[1]);
		return -EINVAL;
	}

	if (buff[1] == 1)
		buff[2] = buff[2] & 0x00FF;

	ts_set_touch_reg((u16)buff[0], (u16)buff[2]);
	input_info(true, &ts->client->dev,
			"%s: write touch reg [addr:0x%x][byte:0x%x][data:0x%x]\n",
			__func__, buff[0], buff[1], buff[2]);

	return size;
}
#endif

#if !defined(CONFIG_SAMSUNG_PRODUCT_SHIP)
static DEVICE_ATTR_RW(read_reg_data);
static DEVICE_ATTR_WO(write_reg_data);
#endif

static struct attribute *cmd_attributes[] = {
#if !defined(CONFIG_SAMSUNG_PRODUCT_SHIP)
	&dev_attr_read_reg_data.attr,
	&dev_attr_write_reg_data.attr,
#endif
	NULL,
};

static struct attribute_group cmd_attr_group = {
	.attrs = cmd_attributes,
};

struct attribute_group *zt_get_attr_group(void)
{
    return &cmd_attr_group;
}
