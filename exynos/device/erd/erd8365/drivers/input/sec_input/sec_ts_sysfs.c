// SPDX-License-Identifier: GPL-2.0
/*
 * sec_ts_sysfs.c
 *
 * driver supporting debug functions for Samsung touch device
 *
 * COPYRIGHT(C) Samsung Electronics Co., Ltd. 2006-2011 All Right Reserved.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include <linux/module.h>
#include <linux/sysfs.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/slab.h>

#include "sec_ts.h"
#include "sec_ts_sysfs.h"
#include "sec_input_common.h"

static ssize_t get_common_hw_param(struct sec_ts_plat_data *pdata, char *buf)
{
	char buff[SEC_INPUT_HW_PARAM_SIZE];
	char tbuff[SEC_CMD_STR_LEN];
	char mdev[SEC_CMD_STR_LEN];

	memset(mdev, 0x00, sizeof(mdev));
	if (GET_FOLD_ID(pdata->fold) == FOLD_ID_SUB)
		snprintf(mdev, sizeof(mdev), "%s", "2");
	else
		snprintf(mdev, sizeof(mdev), "%s", "");

	memset(buff, 0x00, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TITO%s\":\"%02X%02X%02X%02X\",",
		 mdev, pdata->hw_param.ito_test[0], pdata->hw_param.ito_test[1],
		 pdata->hw_param.ito_test[2], pdata->hw_param.ito_test[3]);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TWET%s\":\"%d\",", mdev, pdata->hw_param.wet_count);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TNOI%s\":\"%d\",", mdev, pdata->hw_param.noise_count);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TCOM%s\":\"%d\",", mdev, pdata->hw_param.comm_err_count);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TCHK%s\":\"%d\",", mdev, pdata->hw_param.checksum_result);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "\"TRIC%s\":\"%d\"", mdev, pdata->hw_param.ic_reset_count);
	strlcat(buff, tbuff, sizeof(buff));

	if (GET_FOLD_ID(pdata->fold) != FOLD_ID_SUB) {
		memset(tbuff, 0x00, sizeof(tbuff));
		snprintf(tbuff, sizeof(tbuff), ",\"TACN\":\"%d\",\"TSCN\":\"%d\",",
			 pdata->hw_param.all_aod_tap_count,
			 pdata->hw_param.all_spay_count);
		strlcat(buff, tbuff, sizeof(buff));

		memset(tbuff, 0x00, sizeof(tbuff));
		snprintf(tbuff, sizeof(tbuff), "\"TMCF\":\"%d\",", pdata->hw_param.mode_change_failed_count);
		strlcat(buff, tbuff, sizeof(buff));

		memset(tbuff, 0x00, sizeof(tbuff));
		snprintf(tbuff, sizeof(tbuff), "\"F_RECAL\":\"%d\",", pdata->hw_param.force_recal_count);
		strlcat(buff, tbuff, sizeof(buff));

		memset(tbuff, 0x00, sizeof(tbuff));
		snprintf(tbuff, sizeof(tbuff), "\"TXEN\":\"%d\"", pdata->hw_param.particle_detect_count);
		strlcat(buff, tbuff, sizeof(buff));
	}

	return snprintf(buf, SEC_INPUT_HW_PARAM_SIZE, "%s", buff);
}

static void clear_common_hw_param(struct sec_ts_plat_data *pdata)
{
	pdata->hw_param.multi_count = 0;
	pdata->hw_param.wet_count = 0;
	pdata->hw_param.noise_count = 0;
	pdata->hw_param.comm_err_count = 0;
	pdata->hw_param.checksum_result = 0;
	pdata->hw_param.all_finger_count = 0;
	pdata->hw_param.all_aod_tap_count = 0;
	pdata->hw_param.all_spay_count = 0;
	pdata->hw_param.mode_change_failed_count = 0;
	pdata->hw_param.ic_reset_count = 0;
	pdata->hw_param.force_recal_count = 0;
	pdata->hw_param.particle_detect_count = 0;
}

static ssize_t prox_power_off_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	input_info(true, plat_data->dev, "%s: %d\n", __func__, plat_data->prox_power_off);
	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d", plat_data->prox_power_off);
}

static ssize_t prox_power_off_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t count)
{
	sec_input_platform_data *plat_data;
	long data;
	int ret;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	ret = kstrtol(buf, 10, &data);
	if (ret < 0)
		return ret;

	plat_data->prox_power_off = data;
	input_info(true, plat_data->dev, "%s: %ld\n", __func__, data);
	return count;
}

static ssize_t support_feature_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	u32 feature = 0;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	if (plat_data->enable_settings_aot)
		feature |= INPUT_FEATURE_ENABLE_SETTINGS_AOT;

	if (plat_data->support_vrr)
		feature |= INPUT_FEATURE_ENABLE_VRR;

	if (plat_data->support_open_short_test)
		feature |= INPUT_FEATURE_SUPPORT_OPEN_SHORT_TEST;

	if (plat_data->support_mis_calibration_test)
		feature |= INPUT_FEATURE_SUPPORT_MIS_CALIBRATION_TEST;

	if (plat_data->support_wireless_tx)
		feature |= INPUT_FEATURE_SUPPORT_WIRELESS_TX;

	if (plat_data->enable_sysinput_enabled)
		feature |= INPUT_FEATURE_ENABLE_SYSINPUT_ENABLED;

	if (plat_data->prox_lp_scan_enabled)
		feature |= INPUT_FEATURE_ENABLE_PROX_LP_SCAN_ENABLED;

	if (plat_data->support_input_monitor)
		feature |= INPUT_FEATURE_SUPPORT_INPUT_MONITOR;

	if (plat_data->rawdata.support)
		feature |= INPUT_FEATURE_SUPPORT_RAWDATA_TRANSFER;

	if (plat_data->rawdata.support_aivf)
		feature |= INPUT_FEATURE_SUPPORT_MOTION_AIVF;

	if (plat_data->rawdata.support_palm)
		feature |= INPUT_FEATURE_SUPPORT_MOTION_PALM;

	if (plat_data->rawdata.support_apd)
		feature |= INPUT_FEATURE_SUPPORT_POCKET_DETECT;

	if (plat_data->rawdata.support_awd)
		feature |= INPUT_FEATURE_SUPPORT_MOTION_AWD;

	if (plat_data->support_particle_detection)
		feature |= INPUT_FEATURE_SUPPORT_PARTICLE_DETECT;

	input_info(true, plat_data->dev, "%s: %d%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n",
		 __func__, feature,
		 feature & INPUT_FEATURE_ENABLE_SETTINGS_AOT ? " aot" : "",
		 feature & INPUT_FEATURE_ENABLE_PRESSURE ? " pressure" : "",
		 feature & INPUT_FEATURE_ENABLE_VRR ? " vrr" : "",
		 feature & INPUT_FEATURE_SUPPORT_OPEN_SHORT_TEST ? " openshort" : "",
		 feature & INPUT_FEATURE_SUPPORT_MIS_CALIBRATION_TEST ? " miscal" : "",
		 feature & INPUT_FEATURE_SUPPORT_WIRELESS_TX ? " wirelesstx" : "",
		 feature & INPUT_FEATURE_SUPPORT_INPUT_MONITOR ? " inputmonitor" : "",
		 feature & INPUT_FEATURE_ENABLE_SYSINPUT_ENABLED ? " SE" : "",
		 feature & INPUT_FEATURE_ENABLE_PROX_LP_SCAN_ENABLED ? " LPSCAN" : "",
		 feature & INPUT_FEATURE_SUPPORT_RAWDATA_TRANSFER ? " RAW" : "",
		 feature & INPUT_FEATURE_SUPPORT_MOTION_AIVF ? " AIVF" : "",
		 feature & INPUT_FEATURE_SUPPORT_MOTION_PALM ? " PALM" : "",
		 feature & INPUT_FEATURE_SUPPORT_POCKET_DETECT ? " POCKET" : "",
		 feature & INPUT_FEATURE_SUPPORT_MOTION_AWD ? " AWD" : "",
		 feature & INPUT_FEATURE_SUPPORT_PARTICLE_DETECT ? " PARTICLE" : "");


	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d", feature);
}

static DEVICE_ATTR_RW(prox_power_off);
static DEVICE_ATTR_RO(support_feature);

static struct attribute *tsp_sysfs_attrs[] = {
	&dev_attr_prox_power_off.attr,
	&dev_attr_support_feature.attr,
	NULL,
};

static struct attribute_group tsp_sysfs_attr_group = {
	.attrs = tsp_sysfs_attrs,
};


static ssize_t hw_param_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	char buff[SEC_INPUT_HW_PARAM_SIZE];

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	memset(buff, 0x00, sizeof(buff));
	get_common_hw_param(plat_data, buff);

	if (plat_data->sysfs_data.common_attrs[TSP_SYSFS_HW_PARAM]->show) {
		plat_data->sysfs_data.common_attrs[TSP_SYSFS_HW_PARAM]->show(plat_data->dev,
			buff + strlen(buff), SEC_INPUT_HW_PARAM_SIZE - strlen(buff));
	}

	input_info(true, dev, "%s: %s\n", __func__, buff);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}

/* clear param */
static ssize_t hw_param_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t count)
{
	sec_input_platform_data *plat_data;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	clear_common_hw_param(plat_data);

	return count;
}
static DEVICE_ATTR_RW(hw_param);

static ssize_t sensitivity_mode_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	char buff[SENSITIVITY_POINT_CNT * 10] = { 0 };

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_SENSITIVITY];

	if (atomic_read(&plat_data->power_state) == SEC_INPUT_STATE_POWER_OFF) {
		input_info(true, dev, "%s: power off in IC\n", __func__);
		return 0;
	}

	if (attr_vendor && attr_vendor->show) {
		int size = attr_vendor->show(plat_data->dev, buff, sizeof(buff));

		if (size > 0)
			return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
	}
	return 0;
}

static ssize_t sensitivity_mode_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t count)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	int ret;
	unsigned long value = 0;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_SENSITIVITY];

	if (atomic_read(&plat_data->power_state) == SEC_INPUT_STATE_POWER_OFF) {
		input_info(true, dev, "%s: power off in IC\n", __func__);
		return 0;
	}

	if (count > 2)
		return -EINVAL;

	ret = kstrtoul(buf, 10, &value);
	if (ret != 0)
		return ret;

	if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF)) {
		input_err(true, dev, "%s: power off in IC\n", __func__);
		return 0;
	}

	input_info(true, dev, "%s: enable:%ld\n", __func__, value);

	if (attr_vendor && attr_vendor->store)
		attr_vendor->store(plat_data->dev, buf, count, (int)value);

	input_info(true, dev, "%s: done\n", __func__);

	return count;
}
static DEVICE_ATTR_RW(sensitivity_mode);

static ssize_t fod_pos_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	char buff[3] = { 0 };
	int i;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_FOD_POS];

	if (!plat_data->support_fod) {
		input_err(true, dev, "%s: fod is not supported\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "NA");
	}

	if (!plat_data->fod_data.vi_size) {
		input_err(true, dev, "%s: not read fod_info yet\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "NG");
	}

	if (attr_vendor && attr_vendor->show) {
		if (attr_vendor->show(plat_data->dev, buf, SEC_CMD_BUF_SIZE) < 0)
			return snprintf(buf, SEC_CMD_BUF_SIZE, "NG");
	}

	for (i = 0; i < plat_data->fod_data.vi_size; i++) {
		snprintf(buff, 3, "%02X", plat_data->fod_data.vi_data[i]);
		strlcat(buf, buff, SEC_CMD_BUF_SIZE);
	}

	return strlen(buf);
}
static DEVICE_ATTR_RO(fod_pos);

static ssize_t virtual_prox_show(struct device *dev, struct device_attribute *attr,
					char *buf)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	int retval = 0;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_VIRTUAL_PROX];

	if (!plat_data->support_ear_detect) {
		input_err(true, dev, "%s: ear detect is not supported\n", __func__);
		return snprintf(buf, SEC_CMD_BUF_SIZE, "NA");
	}

	if (attr_vendor && attr_vendor->show)
		retval = attr_vendor->show(plat_data->dev, buf, SEC_CMD_BUF_SIZE);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d", retval);
}

static ssize_t virtual_prox_store(struct device *dev, struct device_attribute *attr,
					const char *buf, size_t count)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	int ret;
	u8 data;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_VIRTUAL_PROX];

	if (!plat_data->support_ear_detect) {
		input_err(true, dev, "%s: ear detection is not supported\n", __func__);
		return -ENODEV;
	}

	if (atomic_read(&plat_data->power_state) == SEC_INPUT_STATE_POWER_OFF) {
		input_err(true, dev, "%s: IC is OFF\n", __func__);
		return count;
	}

	ret = kstrtou8(buf, 8, &data);
	if (ret < 0)
		return ret;

	if (data != 0 && data != 1 && data != 3) {
		input_err(true, dev, "%s: %d is wrong param\n", __func__, data);
		return -EINVAL;
	}
	plat_data->mode.type.ear_detect = data;

	if (attr_vendor && attr_vendor->store)
		attr_vendor->store(plat_data->dev, buf, count, data);

	input_info(true, dev, "%s: %d\n", __func__, data);

	return count;
}
static DEVICE_ATTR_RW(virtual_prox);

static ssize_t fod_info_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	return sec_ts_get_fod_info(plat_data, buf);
}
static DEVICE_ATTR_RO(fod_info);

static ssize_t aod_active_area_show(struct device *dev,
	struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	input_info(true, plat_data->dev, "%s: top:%d, edge:%d, bottom:%d\n",
		 __func__, plat_data->aod_data.active_area[0],
		 plat_data->aod_data.active_area[1], plat_data->aod_data.active_area[2]);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%d,%d,%d",
		 plat_data->aod_data.active_area[0], plat_data->aod_data.active_area[1],
		 plat_data->aod_data.active_area[2]);
}
static DEVICE_ATTR_RO(aod_active_area);

static ssize_t debug_info_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;
	char buff[INPUT_DEBUG_INFO_SIZE];
	char tbuff[128];

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_DEBUG_INFO];

	if (sizeof(tbuff) > INPUT_DEBUG_INFO_SIZE)
		input_info(true, dev, "%s: buff_size[%d], tbuff_size[%ld]\n",
				__func__, INPUT_DEBUG_INFO_SIZE, sizeof(tbuff));

	memset(buff, 0x00, sizeof(buff));
	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "FW: (I)%02X%02X%02X%02X / (B)%02X%02X%02X%02X\n",
			plat_data->img_version_of_ic[0], plat_data->img_version_of_ic[1],
			plat_data->img_version_of_ic[2], plat_data->img_version_of_ic[3],
			plat_data->img_version_of_bin[0], plat_data->img_version_of_bin[1],
			plat_data->img_version_of_bin[2], plat_data->img_version_of_bin[3]);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "ic_reset_count %d\nchecksum bit %d\n",
			plat_data->hw_param.ic_reset_count,
			plat_data->hw_param.checksum_result);
	strlcat(buff, tbuff, sizeof(buff));

	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), "EVENT_STATUS: WET:%d GLOVE:%d GAME:%d NOISE:%d COVER:%d NOTE:%d TA:%d WIRELESS:%d SIP:%d LS:%d PK:%d CALL:%d\n",
				plat_data->ic_mode_status.wet, plat_data->ic_mode_status.glove,
				plat_data->ic_mode_status.game, plat_data->ic_mode_status.noise,
				plat_data->ic_mode_status.cover, plat_data->ic_mode_status.note,
				plat_data->ic_mode_status.ta, plat_data->ic_mode_status.wireless,
				plat_data->ic_mode_status.sip, plat_data->ic_mode_status.lowsen,
				plat_data->ic_mode_status .pocket, plat_data->ic_mode_status.call);
	strlcat(buff, tbuff, sizeof(buff));

	if (attr_vendor && attr_vendor->show)
		attr_vendor->show(plat_data->dev, buff+strlen(buff), INPUT_DEBUG_INFO_SIZE-strlen(buff));

		input_info(true, dev, "%s: size: %ld\n", __func__, strlen(buff));

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}
static DEVICE_ATTR_RO(debug_info);

static ssize_t get_lp_dump_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	sec_input_platform_data *plat_data;
	struct sec_input_sysfs_attr *attr_vendor;

	SEC_NULL_RETURN_ZERO(dev);
	SEC_NULL_RETURN_ZERO(buf);

	plat_data = dev_get_drvdata(dev);
	SEC_NULL_RETURN_ZERO(plat_data);

	attr_vendor = plat_data->sysfs_data.common_attrs[TSP_SYSFS_GET_LP_DUMP];

	if (sec_input_cmp_ic_status(plat_data, CHECK_POWEROFF)) {
		input_err(true, plat_data->dev, "%s: Touch is stopped!\n", __func__);
		if (buf)
			return snprintf(buf, SEC_CMD_BUF_SIZE, "TSP turned off");
		else
			return 0;
	}

	if (plat_data->cmd_data.cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
		input_err(true, plat_data->dev, "%s: Factory test is ongoing!\n", __func__);
		if (buf)
			return snprintf(buf, SEC_CMD_BUF_SIZE, "Factory test is ongoing");
		else
			return 0;
	}

	if (attr_vendor && attr_vendor->show)
		attr_vendor->show(plat_data->dev, buf, PAGE_SIZE);

	return strlen(buf);
}
static DEVICE_ATTR_RO(get_lp_dump);

static int tsp_sysfs_create_attr(struct device *dev, int id, bool create)
{
	sec_input_platform_data *pdata;
	const struct attribute *attr;
	int ret;

	SEC_NULL_RETURN_ERR(dev);
	pdata = dev_get_drvdata(dev);

	switch (id) {
	case TSP_SYSFS_HW_PARAM:
		attr = &dev_attr_hw_param.attr;
		break;
	case TSP_SYSFS_GET_LP_DUMP:
		attr = &dev_attr_get_lp_dump.attr;
		break;
	case TSP_SYSFS_SENSITIVITY:
		attr = &dev_attr_sensitivity_mode.attr;
		break;
	case TSP_SYSFS_FOD_POS:
		attr = &dev_attr_fod_pos.attr;
		break;
	case TSP_SYSFS_FOD_INFO:
		attr = &dev_attr_fod_info.attr;
		break;
	case TSP_SYSFS_AOD_ACTIVE_AREA:
		attr = &dev_attr_aod_active_area.attr;
		break;
	case TSP_SYSFS_VIRTUAL_PROX:
		attr = &dev_attr_virtual_prox.attr;
		break;
	case TSP_SYSFS_DEBUG_INFO:
		attr = &dev_attr_debug_info.attr;
		break;
	case TSP_SYSFS_ENABLED_TDDI:
		pdata->ic_info.tddi = true;
		return 0;
	default:
		return SEC_ERROR;
	}
	if (create) {
		ret = sysfs_create_file(&dev->kobj, attr);
		if (ret) {
			input_err(true, dev, "%s Failed(%d) to create attr (%d)\n", __func__, id, ret);
			return ret;
		}
	} else {
		sysfs_remove_file(&dev->kobj, attr);
	}
	input_info(true, dev, "%s: %s attr(%d) done\n", __func__, create ? "create":"remove", id);
	return 0;
}
static void tsp_syfs_register_common(sec_input_platform_data *pdata, struct sec_input_sysfs_attr *sysfs, int sysfs_len)
{
	int i, attr;

	SEC_NULL_RETURN(pdata);
	SEC_NULL_RETURN(sysfs);

	pdata->ic_info.tddi = false;
	for (i = 0; i < sysfs_len; i++) {
		attr = sysfs[i].attr;
		if (attr < 1 || attr > TSP_SYSFS_MAX)
			continue;

		if (tsp_sysfs_create_attr(pdata->sec_dev, attr, true) < 0)
			pdata->sysfs_data.common_attrs[attr] = NULL;
		else
			pdata->sysfs_data.common_attrs[attr] =  &sysfs[i];
	}
}
static void tsp_syfs_unregister_common(sec_input_platform_data *pdata)
{
	int attr;

	SEC_NULL_RETURN(pdata);

	for (attr = 1; attr < TSP_SYSFS_MAX; attr++) {
		if (pdata->sysfs_data.common_attrs[attr])
			tsp_sysfs_create_attr(pdata->sec_dev, attr, false);
	}
}

int sec_ts_sysfs_init(sec_input_platform_data *pdata, struct sec_input_sysfs_attr *sysfs, int sysfs_len)
{
	int ret;
	struct device *dev;

	SEC_NULL_RETURN_ERR(pdata);
	SEC_NULL_RETURN_ERR(sysfs);
	dev = pdata->sec_dev;

	ret = sysfs_create_group(&dev->kobj, &tsp_sysfs_attr_group);
	if (ret) {
		input_err(true, dev, "%s Failed(%d) to create sec sysfs group\n", __func__, ret);
		return ret;
	}

	tsp_syfs_register_common(pdata, sysfs, sysfs_len);
	input_info(true, dev, "%s : done\n", __func__);

	return 0;
}

/**
 * sec_sysfs_exit - Cleanup the common sysfs module for a given device.
 * @dev: The device for which sysfs attributes are being removed.
 *
 * This function removes the common sysfs attribute group from the device.
 */
void sec_ts_sysfs_exit(sec_input_platform_data *pdata)
{
	SEC_NULL_RETURN(pdata);

	tsp_syfs_unregister_common(pdata);
	sysfs_remove_group(&pdata->sec_dev->kobj, &tsp_sysfs_attr_group);
}
MODULE_DESCRIPTION("Samsung TSP sysfs management");
MODULE_LICENSE("GPL");
