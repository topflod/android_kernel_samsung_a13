#include "focaltech_core.h"
#include "focaltech_sysfs.h"
/**************************************************************************************************/
/* for bigdata */
/* read param */
int fts_hw_param_show(struct device *dev, char *buf, size_t count)
{
	char buff[SEC_INPUT_HW_PARAM_SIZE];
	char tbuff[SEC_CMD_STR_LEN];
	char mdev[SEC_CMD_STR_LEN];
	struct fts_ts_data *ts =  (struct fts_ts_data *)dev_get_drvdata(dev);

	if (IS_ERR_OR_NULL(ts)) {
		input_err(true, NULL, "%s: fts_ts_data is null\n", __func__);
		return 0;
	}
	memset(mdev, 0x00, sizeof(mdev));
	snprintf(mdev, sizeof(mdev), "%s", "");

	memset(buff, 0x00, sizeof(buff));
	/* module_id */
	memset(tbuff, 0x00, sizeof(tbuff));

	snprintf(tbuff, sizeof(tbuff), ",\"TMOD%s\":\"FT%02X%02X%02X%c%01X\"",
			mdev, ts->pdata->img_version_of_ic[SEC_INPUT_FW_VER_PROJECT_ID],
			ts->pdata->img_version_of_ic[SEC_INPUT_FW_MODULE_VER], ts->pdata->img_version_of_ic[SEC_INPUT_FW_VER], '0', 0);
	strlcat(buff, tbuff, sizeof(buff));

	/* vendor_id */
	memset(tbuff, 0x00, sizeof(tbuff));
	snprintf(tbuff, sizeof(tbuff), ",\"TVEN%s\":\"%s\"", mdev, ts->pdata->ic_info.name);
	strlcat(buff, tbuff, sizeof(buff));

	input_info(true, ts->dev, "%s: %s\n", __func__, buff);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}

int fts_sensitivity_mode_show(struct device *dev, char *buf, size_t count)
{
	int ret = 0, i;
	u8 cmd = FTS_REG_SENSITIVITY_VALUE;
	u8 data[18] = { 0 };
	short diff[9] = { 0 };
	char buff[10 * 9] = { 0 };

	ret = fts_write_reg(FTS_REG_SNR_BUFF_COUNTER, 0);
	if (ret < 0)
		FTS_ERROR("failed to start snr non touched test, ret=%d", ret);

	ret = fts_read(&cmd, 1, data, 18);
	if (ret < 0)
		FTS_ERROR("read sensitivity data failed");

	for (i = 0; i < 9; i++)
		diff[i] = (data[2 * i] << 8) + data[2 * i + 1];

	snprintf(buff, sizeof(buff), "%d,%d,%d,%d,%d,%d,%d,%d,%d",
			diff[0], diff[1], diff[2],
			diff[3], diff[4], diff[5],
			diff[6], diff[7], diff[8]);
	FTS_INFO("%s", buff);

	return snprintf(buf, SEC_CMD_BUF_SIZE, "%s", buff);
}

int fts_sensitivity_mode_store(struct device *dev, const char *buf, size_t count, int value)
{
	int ret;
	u8 enable;
	int retry = 3;
	enable = value & 0xFF;

	if (enable) {
		ret = fts_write_reg(FTS_REG_CODE_BANK_MODE, 0x1);
		if (ret < 0) {
			FTS_ERROR("failed to write FTS_REG_CODE_BANK_MODE, ret=%d", ret);
			goto out;
		}
		sec_delay(50);

		ret = fts_write_reg(FTS_REG_BANK_MODE, 0x0);
		if (ret < 0) {
			FTS_ERROR("failed to write bank mode %d, ret=%d", value, ret);
			goto out;
		}

		ret = fts_write_reg(FTS_REG_POWER_MODE, 0x00);
		if (ret < 0) {
			FTS_ERROR("failed to write power mode 0x00, ret=%d", ret);
			goto out;
		}

		ret = fts_write_reg(FTS_REG_SENSITIVITY_MODE, 0x01);
		if (ret < 0) {
			FTS_ERROR("failed to write sensitivity mode %d, ret=%d", value, ret);
			goto out;
		}
	} else {
		ret = fts_write_reg(FTS_REG_SENSITIVITY_MODE, 0x00);
		if (ret < 0) {
			FTS_ERROR("failed to write sensitivity mode %d, ret=%d", value, ret);
			goto out;
		}

		ret = fts_write_reg(FTS_REG_CODE_BANK_MODE, 0x0);
		if (ret < 0) {
			FTS_ERROR("failed to write FTS_REG_CODE_BANK_MODE, ret=%d", ret);
			goto out;
		}
		sec_delay(50);
	}

out:
	FTS_INFO("%s %s", value ? "on" : "off", (ret < 0) ? "fail" : "success");

	if ((ret < 0) && (retry > 0)) {
		retry--;

		ret = fts_write_reg(FTS_REG_SENSITIVITY_MODE, 0x00);
		if (ret < 0) {
			FTS_ERROR("failed to write sensitivity mode %d, ret=%d", value, ret);
			goto out;
		}

		ret = fts_write_reg(FTS_REG_CODE_BANK_MODE, 0x0);
		if (ret < 0) {
			FTS_ERROR("failed to write FTS_REG_CODE_BANK_MODE, ret=%d", ret);
			goto out;
		}
		sec_delay(50);
	}

	return 0;
}

int fts_virtual_prox_show(struct device *dev, char *buf, size_t count)
{
    struct fts_ts_data *ts_data =  (struct fts_ts_data *)dev_get_drvdata(dev);

	FTS_INFO("hover = %d", ts_data->hover_event);

	return ts_data->hover_event != 3 ? 0 : 3;
}

int fts_virtual_prox_store(struct device *dev, const char *buf, size_t count, int value)
{
	struct fts_ts_data *ts_data =  (struct fts_ts_data *)dev_get_drvdata(dev);
	int ret;

	FTS_INFO("ear detect mode(%d)", ts_data->pdata->mode.type.ear_detect);

	ret = fts_write_reg(FTS_REG_PROXIMITY_MODE, ts_data->pdata->mode.type.ear_detect);
	if (ret < 0) {
		FTS_ERROR("send ear detect cmd failed");
	}

	return count;
}

int fts_fod_pos_show(struct device *dev, char *buf, size_t count)
{
	struct fts_ts_data *ts_data = (struct fts_ts_data *)dev_get_drvdata(dev);
	int ret;

	ts_data->pdata->fod_data.vi_data[0] = FOD_VI_DATA;
	ret = fts_read(ts_data->pdata->fod_data.vi_data, 1, ts_data->pdata->fod_data.vi_data, ts_data->pdata->fod_data.vi_size);
	if (ret < 0) {
		FTS_ERROR("read fod vi data fail");
		return ret;
	}

	return 0;
}

int fts_burst_read(u8 addr, u8 *buf, int len)
{
	int ret = 0;
	int i = 0;
	int packet_length = 0;
	int packet_num = 0;
	int packet_remainder = 0;
	int offset = 0;
	int byte_num = len;
	int byte_per_time = 128;

	packet_num = byte_num / byte_per_time;
	packet_remainder = byte_num % byte_per_time;
	if (packet_remainder)
		packet_num++;

	if (byte_num < byte_per_time) {
		packet_length = byte_num;
	} else {
		packet_length = byte_per_time;
	}
	/* FTS_TEST_DBG("packet num:%d, remainder:%d", packet_num, packet_remainder); */

	ret = fts_read(&addr, 1, &buf[offset], packet_length);
	if (ret < 0) {
		FTS_ERROR("read buffer fail");
		return ret;
	}
	for (i = 1; i < packet_num; i++) {
		offset += packet_length;
		if ((i == (packet_num - 1)) && packet_remainder) {
			packet_length = packet_remainder;
		}

		ret = fts_read(NULL, 0, &buf[offset], packet_length);
		if (ret < 0) {
			FTS_ERROR("read buffer fail");
			return ret;
		}
	}

	return 0;
}

int fts_get_lp_dump_show(struct device *dev, char *buf, size_t count)
{
	int i = 0;
	int ret = 0;
	int cnt = 0;
	int start_index = 0;
	u8 event_num = 0;
	u8 data_buf[512] = {0};
	u8 *frame_data = NULL;

	ret = fts_burst_read(0xD9, data_buf, 502);
	if (ret < 0) {
		FTS_ERROR("Failed to read lp dump");
		cnt += snprintf(buf + cnt, PAGE_SIZE, "NG, Failed to read lp dump\n");
		goto out;
	}

	event_num = data_buf[0];
	start_index = data_buf[1];
	if (start_index > 100) {
		cnt += snprintf(buf + cnt, PAGE_SIZE, "no event\n");
		goto out;
	}

	frame_data = data_buf + 2;
	cnt += snprintf(buf + cnt, PAGE_SIZE, "The number of event is %d, start index %d\n", event_num, start_index);
	for (i = 0; i < 100; i++) {
		if (start_index < 0)
			start_index = 99;

		cnt += snprintf(buf + cnt, PAGE_SIZE, "%03d : %02X%02X%02X%02X%02X\n", i,
							frame_data[start_index * 5],
							frame_data[start_index * 5 + 1],
							frame_data[start_index * 5 + 2],
							frame_data[start_index * 5 + 3],
							frame_data[start_index * 5 + 4]);
		start_index--;
	}

out:
	return cnt;
}

static ssize_t get_scap_rx_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	int ret = 0;
    int i = 0;
	int count = 0;
	u8 data_buf[68] = {0};
    int scap_data[34] = {0};

	ret = fts_burst_read(0x92, data_buf, 68);
	if (ret < 0) {
		FTS_ERROR("Failed to read scap data");
		count += snprintf(buf + count, PAGE_SIZE, "NG, Failed to read scap data\n");
		goto out;
	}

	for (i = 0; i < 68; i = i + 2) {
        scap_data[i >> 1] = (int)(short)((data_buf[i] << 8) + data_buf[i + 1]);
    }

    count += snprintf(buf + count, PAGE_SIZE, "SCap Rx: ");
    for (i = 0; i < 34; i++) {
        count += snprintf(buf + count, PAGE_SIZE, "%5d, ", scap_data[i]);
    }
    count += snprintf(buf + count, PAGE_SIZE, "\n");

out:
	return count;
}

static ssize_t get_scap_delta_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct sec_ts_plat_data *pdata = (struct sec_ts_plat_data *)dev_get_drvdata(dev);
    struct fts_ts_data *ts_data = (struct fts_ts_data *)dev_get_drvdata(pdata->dev);
    //char buff[SEC_CMD_STR_LEN] = { 0 };
    int ret = 0;
    int count = 0;
    int min_value = 0;
    int max_value = 0;
    u8 reg06_val = 0;
    u8 reg09 = 0;
    int *scap_rwadata = NULL;
    int *sraw_tmp = NULL;
    int scb_cnt = 0;
    int byte_num = 0;
    int *data = NULL;
    u8 tx = 0;
    u8 rx = 0;

    FTS_FUNC_ENTER();

    fts_write_reg(0xEE, 1);

    fts_enter_factory_mode();
    fts_read_reg(0x02, &tx);
    fts_read_reg(0x03, &rx);

    byte_num = 2 * (tx * rx);
    data = vmalloc(tx * rx * sizeof(int));
    /* save origin value */
    ret = fts_read_reg(FACTORY_REG_DATA_SELECT, &reg06_val);
    if (ret < 0) {
        FTS_ERROR("read reg06 fail,ret=%d", ret);
        goto out;
    }
    FTS_INFO("reg06_val = [%d]", reg06_val);

    ret = fts_write_reg(FACTORY_REG_DATA_SELECT, 0x01);
    if (ret < 0) {
        FTS_ERROR("set reg06 fail,ret=%d", ret);
        goto out_testmode;
    }

    ret = fts_write_reg(FACTORY_REG_LINE_ADDR, FACTORY_REG_RAWADDR_SET);
    if (ret < 0) {
        FTS_ERROR("failed to write rawdata addr setting");
        goto out_testmode;
    }

    FTS_RAW_INFO("%s", __func__);
    ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC, byte_num, data);
    if (ret < 0) {
        FTS_ERROR("failed to read noise");
        goto out_testmode;
    }

    fts_print_frame(ts_data, (short *)&min_value, (short *)&max_value);
    count += snprintf(buf + count, PAGE_SIZE, "%d,%d", min_value, max_value);


    /***********get scap diff*************/
    memset(data, 0x00, tx * rx * sizeof(int));
    scap_rwadata = data;

    byte_num = (tx + rx) * 2;

    fts_read_reg(0x09, &reg09);
    if (!(reg09 & 0x20)) {
        sraw_tmp = scap_rwadata + scb_cnt;
        fts_write_reg(0x01, 0xAC);
        /*print*/
        FTS_RAW_INFO("water proof on:\n");
        ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC,byte_num, sraw_tmp);
        if (ret < 0) {
            FTS_ERROR("read sc_rawdata fail,ret=%d", ret);
            goto out;
        }

        /* show Scap rawdata */
        fts_print_scap_frame(sraw_tmp, &min_value, &max_value, false);
        count += snprintf(buf + count, PAGE_SIZE, "%d,%d", min_value, max_value);
        scb_cnt += (rx + tx);
    }

    /* water proof off check */
    if (!(reg09 & 0x80)) {
        sraw_tmp = scap_rwadata + scb_cnt;
        fts_write_reg(0x01, 0xAB);
        FTS_RAW_INFO("water proof off:\n");
        ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC,byte_num, sraw_tmp);
        if (ret < 0) {
            FTS_ERROR("read sc_rawdata fail,ret=%d", ret);
            goto out;
        }

        /* show Scap rawdata */
        fts_print_scap_frame(sraw_tmp, &min_value, &max_value, false);
        count += snprintf(buf + count, PAGE_SIZE, "%d,%d", min_value, max_value);
        scb_cnt += (rx + tx);
    }

out_testmode:
    /* set the origin value */
    ret = fts_write_reg(FACTORY_REG_DATA_SELECT, reg06_val);
    if (ret < 0) {
        FTS_ERROR("restore normalize fail,ret=%d", ret);
    }

out:
    vfree(data);

    fts_enter_work_mode();
    return count;
}
static DEVICE_ATTR_RO(get_scap_rx);
static DEVICE_ATTR_RO(get_scap_delta);

static struct attribute *fts_attributes[] = {
	&dev_attr_get_scap_rx.attr,
	&dev_attr_get_scap_delta.attr,
	NULL,
};

static struct attribute_group fts_attr_group = {
	.attrs = fts_attributes,
};

struct attribute_group *fts_get_attr_group(void)
{
    return &fts_attr_group;
}
