/*
 *
 * FocalTech TouchScreen driver.
 *
 * Copyright (c) 2012-2020, Focaltech Ltd. All rights reserved.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#include "focaltech_core.h"
#include "focaltech_pramtest_ft3519.h"
#include "focaltech_sysfs.h"

enum ALL_NODE_TEST_TYPE {
	ALL_NODE_TYPE_SHORT,
	ALL_NODE_TYPE_SCAP_CB,
	ALL_NODE_TYPE_SCAP_RAWDATA,
	ALL_NODE_TYPE_RAWDATA,
	ALL_NODE_TYPE_PANEL_DIFFER,
	ALL_NODE_TYPE_NOISE,
	ALL_NODE_TYPE_PRAM,
	ALL_NODE_TYPE_INT,
	ALL_NODE_TYPE_DELTA_JITTER,
};

static int fts_wait_test_done(u8 cmd, u8 mode, int delayms)
{
	int i, ret;
	u8 rbuff;
	u8 read_addr = 0;
	u8 status_done = 0;
	ktime_t start_time = ktime_get();

	switch (cmd) {
	case DEVICE_MODE_ADDR:
		read_addr = cmd;
		if (mode == FTS_REG_WORKMODE)
			status_done = FTS_REG_WORKMODE;
		else
			status_done = FTS_REG_WORKMODE_FACTORY_VALUE;
		break;
	case FACTORY_REG_SHORT_TEST_EN:
		read_addr = FACTORY_REG_SHORT_TEST_STATE;
		status_done = TEST_RETVAL_AA;
		break;
	case FACTORY_REG_OPEN_START:
		read_addr = FACTORY_REG_OPEN_STATE;
		status_done = TEST_RETVAL_AA;
		break;
	case FACTORY_REG_CLB:
		read_addr = FACTORY_REG_CLB;
		status_done = FACTORY_REG_CLB_DONE;
		break;
	case FACTORY_REG_LCD_NOISE_START:
		read_addr = FACTORY_REG_LCD_NOISE_TEST_STATE;
		status_done = TEST_RETVAL_AA;
		break;

	case FACTROY_REG_SHORT_TEST_EN:
		read_addr = FACTROY_REG_SHORT_TEST_EN;
		status_done = TEST_RETVAL_00;
		break;
	}

	FTS_INFO("write: 0x%02X 0x%02X, need reply: 0x%02X 0x%02X", cmd, mode, read_addr, status_done);

	ret = fts_write_reg(cmd, mode);
	if (ret < 0) {
		FTS_ERROR("failed to write 0x%02X to cmd 0x%02X", mode, cmd);
		return ret;
	}

	sec_delay(delayms);

	for (i = 0; i < FACTORY_TEST_RETRY; i++) {
		ret = fts_read_reg(read_addr, &rbuff);
		if (ret < 0) {
			FTS_ERROR("failed to read 0x%02X", read_addr);
			return ret;
		}

		if (rbuff == status_done) {
			FTS_INFO("read 0x%02X and get 0x%02X success, %lldms taken",
					read_addr, status_done, ktime_ms_delta(ktime_get(), start_time));
			return 0;
		}

		sec_delay(FACTORY_TEST_DELAY);
	}

	FTS_ERROR("[TIMEOUT %lldms] read 0x%02X but failed to get 0x%02X, current:0x%02X",
			ktime_ms_delta(ktime_get(), start_time), read_addr, status_done, rbuff);
	return -EIO;
}

int fts_enter_work_mode(void)
{
	int ret = 0;
	u8 mode = 0;

	FTS_FUNC_ENTER();

	ret = fts_read_reg(DEVICE_MODE_ADDR, &mode);
	if ((ret >= 0) && (mode == FTS_REG_WORKMODE))
		return 0;

	return fts_wait_test_done(DEVICE_MODE_ADDR, FTS_REG_WORKMODE, 200);
}

int fts_enter_factory_mode(void)
{
	int ret = 0;
	u8 mode = 0;

	FTS_FUNC_ENTER();

	ret = fts_read_reg(DEVICE_MODE_ADDR, &mode);
	if ((ret >= 0) && (mode == FTS_REG_WORKMODE_FACTORY_VALUE))
		return 0;

	return fts_wait_test_done(DEVICE_MODE_ADDR, FTS_REG_WORKMODE_FACTORY_VALUE, 200);
}

static void fw_update(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	int ret = 0, update_type;

	fts_release_all_finger();

	update_type = sec->cmd_param[0];

	switch (update_type) {
	case TSP_SDCARD:
	case TSP_BUILT_IN:
	case TSP_SPU:
	case TSP_VERIFICATION:
		ret = fts_fwupg_func(update_type, true);
		break;
	default:
		ret = -EINVAL;
		FTS_ERROR("not supported %d", update_type);
		break;
	}

	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		FTS_ERROR("failed [%d]", ret);
	} else {
		fts_wait_tp_to_valid();
		fts_ex_mode_recovery(ts_data);
		sec->cmd_state = SEC_CMD_STATUS_OK;
		FTS_INFO("success [%d]", ret);
	}
}

void fts_print_frame(struct fts_ts_data *ts, short *min, short *max)
{
	int i = 0;
	int j = 0;
	unsigned char *pStr = NULL;
	unsigned char pTmp[16] = { 0 };
	int lsize = 10 * (ts->tx_num + 1);

	if (ts->rx_num > ts->tx_num)
		lsize = 10 * (ts->rx_num + 1);

	FTS_FUNC_ENTER();

	pStr = kzalloc(lsize, GFP_KERNEL);
	if (pStr == NULL)
		return;

	memset(pStr, 0x0, lsize);
	snprintf(pTmp, sizeof(pTmp), "      RX");
	strlcat(pStr, pTmp, lsize);

	for (i = 0; i < ts->rx_num; i++) {
		snprintf(pTmp, sizeof(pTmp), " %02d ", i);
		strlcat(pStr, pTmp, lsize);
	}
	FTS_RAW_INFO("%s", pStr);

	memset(pStr, 0x0, lsize);
	snprintf(pTmp, sizeof(pTmp), " +");
	strlcat(pStr, pTmp, lsize);

	for (i = 0; i < ts->rx_num; i++) {
		snprintf(pTmp, sizeof(pTmp), "----");
		strlcat(pStr, pTmp, lsize);
	}

	FTS_RAW_INFO("%s", pStr);

	*min = *max = ts->pFrame[0];

	for (i = 0; i < ts->tx_num; i++) {
		memset(pStr, 0x0, lsize);
		snprintf(pTmp, sizeof(pTmp), "Tx%02d | ", i);
		strlcat(pStr, pTmp, lsize);

		for (j = 0; j < ts->rx_num; j++) {
			snprintf(pTmp, sizeof(pTmp), " %3d", ts->pFrame[(i * ts->rx_num) + j]);

			if (ts->pFrame[(i * ts->rx_num) + j] < *min)
				*min = ts->pFrame[(i * ts->rx_num) + j];

			if (ts->pFrame[(i * ts->rx_num) + j] > *max)
				*max = ts->pFrame[(i * ts->rx_num) + j];

			strlcat(pStr, pTmp, lsize);
		}
		FTS_RAW_INFO("%s", pStr);
	}
	kfree(pStr);

	FTS_RAW_INFO("min:%d, max:%d", *min, *max);
}

void fts_print_scap_frame(int *data, int *min, int *max, bool tx_first)
{
	int i = 0;
	int node_num = 0;
	char *pStr = NULL;
	int size = 0;
	int cnt = 0;
	struct fts_ts_data *ts = fts_data;
	int first_cnt = 0;
	char *first_label, *second_label;

	size = (ts->rx_num + ts->tx_num) * 10;
	pStr = kzalloc(size, GFP_KERNEL);
	if (pStr == NULL)
		return;

	memset(pStr, 0x0, size);
	node_num = ts->rx_num + ts->tx_num;
	*min = *max = data[0];

	if (tx_first) {
		first_cnt = ts->tx_num;
		first_label = "Tx: ";
		second_label = "Rx: ";
	} else {
		first_cnt = ts->rx_num;
		first_label = "Rx: ";
		second_label = "Tx: ";
	}

	FTS_RAW_INFO("%s", first_label);
	for (i = 0; i < first_cnt; i++) {
		cnt += sprintf(pStr + cnt, "%6d, ", data[i]);
		if (*min > data[i])
			*min = data[i];

		if (*max < data[i])
			*max = data[i];
	}
	FTS_RAW_INFO("%s", pStr);

	FTS_RAW_INFO("%s", second_label);
	cnt = 0;
	memset(pStr, 0x0, size);
	for (i = first_cnt; i < node_num; i++) {
		cnt += sprintf(pStr + cnt, "%6d, ", data[i]);
		if (*min > data[i])
			*min = data[i];

		if (*max < data[i])
			*max = data[i];
	}
	FTS_RAW_INFO("%s", pStr);
	FTS_RAW_INFO("min:%d, max:%d", *min, *max);
	kfree(pStr);
}

int fts_test_read(u8 addr, u8 *readbuf, int readlen)
{
	int ret = 0;
	int i = 0;
	int packet_length = 0;
	int packet_num = 0;
	int packet_remainder = 0;
	int offset = 0;
	int byte_num = readlen;

	packet_num = byte_num / BYTES_PER_TIME;
	packet_remainder = byte_num % BYTES_PER_TIME;
	if (packet_remainder)
		packet_num++;

	if (byte_num < BYTES_PER_TIME) {
		packet_length = byte_num;
	} else {
		packet_length = BYTES_PER_TIME;
	}
	/* FTS_TEST_DBG("packet num:%d, remainder:%d", packet_num, packet_remainder); */

	ret = fts_read(&addr, 1, &readbuf[offset], packet_length);
	if (ret < 0) {
		FTS_ERROR("read buffer fail");
		return ret;
	}
	for (i = 1; i < packet_num; i++) {
		offset += packet_length;
		if ((i == (packet_num - 1)) && packet_remainder) {
			packet_length = packet_remainder;
		}

		ret = fts_read(NULL, 0, &readbuf[offset], packet_length);
		if (ret < 0) {
			FTS_ERROR("read buffer fail");
			return ret;
		}
	}

	return 0;
}


int read_mass_data(u8 addr, int byte_num, int *buf)
{
	int ret = 0;
	int i = 0;
	u8 *data = NULL;

	data = (u8 *)kzalloc(byte_num * sizeof(u8), GFP_KERNEL);
	if (NULL == data) {
		FTS_ERROR("mass data buffer malloc fail");
		return -ENOMEM;
	}

	/* read rawdata buffer */
	FTS_INFO("mass data len:%d", byte_num);
	ret = fts_test_read(addr, data, byte_num);
	if (ret < 0) {
		FTS_ERROR("read mass data fail");
		goto read_massdata_err;
	}

	for (i = 0; i < byte_num; i = i + 2) {
		buf[i >> 1] = (int)(short)((data[i] << 8) + data[i + 1]);
	}

	ret = 0;
read_massdata_err:
	if (data)
		kfree(data);
	return ret;
}


static int fts_abs(int value)
{
	if (value < 0)
		value = 0 - value;

	return value;
}

int get_cb_sc(u8 wp, int byte_num, int *cb_buf)
{
	int ret = 0;
	int i = 0;
	int offset = 0;
	uint8_t cb_addr = FACTORY_REG_MC_SC_CB_ADDR;
	uint8_t off_addr = FACTORY_REG_MC_SC_CB_ADDR_OFF;
	uint8_t *cb = NULL;

	cb = (uint8_t *)kzalloc(byte_num * sizeof(uint8_t), GFP_KERNEL);
	if (NULL == cb) {
		FTS_ERROR("malloc memory for cb buffer fail");
		return -1;
	}

	ret = fts_write_reg(FACTORY_REG_MC_SC_MODE, wp);
	if (ret < 0) {
		FTS_ERROR("get mc_sc mode fail");
		goto cb_err;
	}

	ret = fts_wait_test_done(0x00, 0xc0, 20);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata scan");
		goto cb_err;
	}

	ret = fts_write_reg(off_addr, offset);
	if (ret < 0) {
		FTS_ERROR("write cb addr offset fail");
		goto cb_err;
	}

	fts_read(&cb_addr, 1, cb, byte_num);

	for (i = 0; i < byte_num; i = i + 2) {
		cb_buf[i >> 1] = (int)(((int)(cb[i]) << 8) + cb[i + 1]);
	}

	ret = 0;
cb_err:
	if (cb)
		kfree(cb);
	return ret;
}

static void get_short(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0, i;
	int min_value, max_value;
	u8 short_delay = 0;
	int offset_val = 0;
	u8 offset_buf[2] = {0};
	int denominator = 0;
	int code = 0;
	int code_1 = 1437;
	int min_cc = 1200;
	int numerator = 0;
	int ch_num = 0;
	int *adc_data = NULL;
	int *short_data = NULL;
	u8 cmd = 0;
	int result = 0;
	min_value = max_value = 0;

	FTS_FUNC_ENTER();

	ch_num = ts_data->tx_num + ts_data->rx_num;
	memset(ts_data->pFrame, 0x00, ts_data->pFrame_size);
	adc_data = ts_data->pFrame;
	short_data = kzalloc(ch_num * sizeof(int), GFP_KERNEL);
	ret = fts_read_reg(FACTROY_REG_SHORT_RES_LEVEL, &short_delay);
	if (ret < 0) {
		FTS_ERROR("read 5A fails");
		goto out;
	}

	ret = fts_wait_test_done(FACTROY_REG_SHORT_TEST_EN, FACTROY_REG_SHORT_OFFSET, 500);
	if (ret < 0) {
		FTS_ERROR("failed to read offset");
		goto out;
	}

	cmd = FACTORY_REG_SHORT_ADDR_MC;
	ret = fts_read(&cmd, 1, offset_buf, 2);
	if (ret < 0) {
		FTS_ERROR("write short test mode fail");
		goto out;
	}

	offset_val = (offset_buf[0] << 8) + offset_buf[1];
	offset_val -= 1024;

	ret = fts_write_reg(FACTROY_REG_SHORT_RES_LEVEL, 0x01);
	if (ret < 0) {
		FTS_ERROR("write 5A fails,ret:%d", ret);
		goto out;
	}

	ret = fts_wait_test_done(FACTROY_REG_SHORT_TEST_EN, FACTROY_REG_SHORT_CA, 500);
	if (ret < 0) {
		FTS_ERROR("failed to do short test");
		goto out;
	}

	ret = read_mass_data(FACTORY_REG_SHORT_ADDR_MC, (ch_num + 1) * 2, adc_data);
	if (ret < 0) {
		FTS_ERROR("get short(adc) data fail");
	}

	/* calculate resistor */
	for (i = 0; i < ch_num; i++) {
		code = adc_data[i];
		denominator = code_1 - code;
		if (denominator <= 0) {
			short_data[i] = min_cc;
		} else {
			numerator = (code - offset_val + 395) * 111;
			short_data[i] = fts_abs(numerator / denominator - 3);
		}
	}

	FTS_RAW_INFO("%s", __func__);
	fts_print_scap_frame(adc_data, &min_value, &max_value, true);
	fts_print_scap_frame(short_data, &min_value, &max_value, true);

	if (min_value >= min_cc) {
		result = 1;
		FTS_INFO("Short test result %d, PASS", result);
	} else {
		result = 0;
		FTS_INFO("Short test result %d, NG", result);
	}

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d", result);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "SHORT");
	FTS_RAW_INFO("%s : %s", __func__, buff);
	if (short_data)
		kfree(short_data);
}

static void get_scap_cb(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	int min_value, max_value;

	u8 sc_mode = 0;
	int byte_num = 0;
	int *scap_cb = NULL;
	int *scb_tmp = NULL;
	int scb_cnt = 0;
	min_value = max_value = 0;

	FTS_FUNC_ENTER();

	memset(ts_data->pFrame, 0x00, ts_data->pFrame_size);
	scap_cb = ts_data->pFrame;
	byte_num = (ts_data->tx_num + ts_data->rx_num) * 2;

	ret = fts_read_reg(FACTORY_REG_MC_SC_MODE, &sc_mode);
	if (ret < 0) {
		FTS_ERROR("read sc_mode fail,ret=%d", ret);
		goto out;
	}

	/* water proof on check */
	scb_tmp = scap_cb + scb_cnt;
	/* 1:waterproof 0:non-waterproof */
	ret = get_cb_sc(1, byte_num, scb_tmp);
	if (ret < 0) {
		FTS_ERROR("read sc_cb fail,ret=%d", ret);
		goto out_testmode;
	}

	FTS_RAW_INFO("%s", __func__);
	/* show Scap CB */
	FTS_RAW_INFO("scap_cb in waterproof on mode:");
	fts_print_scap_frame(scb_tmp, &min_value, &max_value, false);

out_testmode:
	if (fts_write_reg(0x44, 0x01) < 0) {
		FTS_ERROR("failed to disable cb test");
		ret = -EIO;
	}

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d,%d", min_value, max_value);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "SCAP_CB");
	FTS_INFO("%s", buff);
}

static void get_scap_rawdata(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	int min_value, max_value;

	int byte_num = 0;
	int *scap_rwadata = NULL;
	int *sraw_tmp = NULL;
	int scb_cnt = 0;
	min_value = max_value = 0;

	FTS_FUNC_ENTER();

	memset(ts_data->pFrame, 0x00, ts_data->pFrame_size);
	scap_rwadata = ts_data->pFrame;

	ret = fts_wait_test_done(DEVICE_MODE_ADDR, FACTORY_REG_START_SCAN, 20);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata scan");
		goto out;
	}

	/* water proof on check */
	sraw_tmp = scap_rwadata + scb_cnt;
	byte_num = (ts_data->tx_num + ts_data->rx_num) * 2;
	/* 1:waterproof 0:non-waterproof */
	ret = fts_write_reg(FACTORY_REG_LINE_ADDR, 0xAC);
	if (ret < 0) {
		FTS_ERROR("wirte line/start addr fail");
		goto out;
	}
	ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC,byte_num, sraw_tmp);
	if (ret < 0) {
		FTS_ERROR("read sc_rawdata fail,ret=%d", ret);
		goto out;
	}

	FTS_RAW_INFO("%s", __func__);
	/* show Scap rawdata */
	FTS_RAW_INFO("scap_rawdata in waterproof on mode:");
	fts_print_scap_frame(sraw_tmp, &min_value, &max_value, false);
out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d,%d", min_value, max_value);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "SCAP_RAWDATA");
	FTS_INFO("%s", buff);
}


static void get_rawdata(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	short min_value = 0, max_value = 0;
	u8 fre = 0;
	u8 fir = 0;
	u8 normalize = 0;
	int byte_num = 0;

	short rawcap[2] = {SHRT_MAX, SHRT_MIN};
	short rawcap_edge[2] = {SHRT_MAX, SHRT_MIN};
	u8 tx = ts_data->tx_num;
	u8 rx = ts_data->rx_num;
	int ii, jj;

	FTS_FUNC_ENTER();

	byte_num = 2 * (ts_data->rx_num * ts_data->tx_num);
	ret = fts_read_reg(FACTORY_REG_NORMALIZE, &normalize);
	if (ret < 0) {
		FTS_ERROR("read normalize fail,ret=%d", ret);
		goto out;
	}

	ret = fts_read_reg(FACTORY_REG_FRE_LIST, &fre);
	if (ret < 0) {
		FTS_ERROR("read 0x0A fail,ret=%d", ret);
		goto out;
	}

	ret = fts_read_reg(FACTORY_REG_FIR, &fir);
	if (ret < 0) {
		FTS_ERROR("read 0xFB error,ret=%d", ret);
		goto out;
	}

	sec_delay(100);

	ret = fts_wait_test_done(DEVICE_MODE_ADDR, FACTORY_REG_START_SCAN, 20);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata scan");
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_LINE_ADDR, FACTORY_REG_RAWADDR_SET);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata addr setting");
		goto out_testmode;
	}

	FTS_RAW_INFO("%s", __func__);
	ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC, byte_num, ts_data->pFrame);
	if (ret < 0) {
		FTS_INFO("failed to read rawdata");
		goto out_testmode;
	}

	fts_print_frame(ts_data, &min_value, &max_value);

	for (ii = 0; ii < rx; ii++) {
		for (jj = 0; jj < tx; jj++) {
			short *rawcap_ptr;

			if (ii == 0 || ii == rx - 1 || jj == 0 || jj == tx - 1)
				rawcap_ptr = rawcap_edge;
			else
				rawcap_ptr = rawcap;

			if (ts_data->pFrame[(ii * tx) + jj] < rawcap_ptr[0])
				rawcap_ptr[0] = ts_data->pFrame[(ii * tx) + jj];
			if (ts_data->pFrame[(ii * tx) + jj] > rawcap_ptr[1])
				rawcap_ptr[1] = ts_data->pFrame[(ii * tx) + jj];
		}
	}
	FTS_RAW_INFO("%s: rawcap:%d,%d rawcap_edge:%d,%d", __func__,
				rawcap[0], rawcap[1], rawcap_edge[0], rawcap_edge[1]);

out_testmode:
	ret = fts_write_reg(FACTORY_REG_NORMALIZE, normalize);
	if (ret < 0) {
		FTS_ERROR("restore normalize fail,ret=%d", ret);
	}

	ret = fts_write_reg(FACTORY_REG_FRE_LIST, fre);
	if (ret < 0) {
		FTS_ERROR("restore 0x0A fail,ret=%d", ret);
	}

	ret = fts_write_reg(FACTORY_REG_FIR, fir);
	if (ret < 0) {
		FTS_ERROR("restore 0xFB fail,ret=%d", ret);
	}

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d,%d", min_value, max_value);
	}

	sec_cmd_set_cmd_result(sec, buff);

	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
		sec_cmd_set_cmd_result_all(sec, buff, "RAWDATA");
		snprintf(buff, SEC_CMD_STR_LEN, "%d,%d", rawcap[0], rawcap[1]);
		sec_cmd_set_cmd_result_all(sec, buff, "TSP_RAWCAP");
		snprintf(buff, SEC_CMD_STR_LEN, "%d,%d", rawcap_edge[0], rawcap_edge[1]);
		sec_cmd_set_cmd_result_all(sec, buff, "TSP_RAWCAP_EDGE");
	}

	FTS_INFO("%s", buff);
}

static void get_panel_differ(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	short min_value, max_value;
	u8 fre = 0;
	u8 fir = 0;
	u8 normalize = 0;
	int byte_num = 0;
	int i = 0;
	min_value = max_value = 0;

	FTS_FUNC_ENTER();

	byte_num = 2 * (ts_data->rx_num * ts_data->tx_num);
	/* save origin value */
	ret = fts_read_reg(FACTORY_REG_NORMALIZE, &normalize);
	if (ret < 0) {
		FTS_ERROR("read normalize fail,ret=%d", ret);
		goto out;
	}

	ret = fts_read_reg(FACTORY_REG_FRE_LIST, &fre);
	if (ret < 0) {
		FTS_ERROR("read 0x0A fail,ret=%d", ret);
		goto out;
	}

	ret = fts_read_reg(FACTORY_REG_FIR, &fir);
	if (ret < 0) {
		FTS_ERROR("read 0xFB fail,ret=%d", ret);
		goto out;
	}

	/* set to overall normalize */
	if (normalize != 0) {
		ret = fts_write_reg(FACTORY_REG_NORMALIZE, 0);
		if (ret < 0) {
			FTS_ERROR("write normalize fail,ret=%d", ret);
			goto out_testmode;
		}
	}

	/* set frequecy high */
	ret = fts_write_reg(FACTORY_REG_FRE_LIST, 0x81);
	if (ret < 0) {
		FTS_ERROR("set frequecy fail,ret=%d", ret);
		goto out_testmode;
	}

	/* fir disable */
	ret = fts_write_reg(FACTORY_REG_FIR, 0);
	if (ret < 0) {
		FTS_ERROR("set fir fail,ret=%d", ret);
		goto out_testmode;
	}

	sec_delay(100);

	ret = fts_wait_test_done(DEVICE_MODE_ADDR, FACTORY_REG_START_SCAN, 20);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata scan");
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_LINE_ADDR, FACTORY_REG_RAWADDR_SET);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata addr setting");
		goto out_testmode;
	}

	FTS_RAW_INFO("%s", __func__);
	ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC, byte_num, ts_data->pFrame);
	if (ret < 0) {
		FTS_INFO("failed to read rawdata");
		goto out_testmode;
	}

	for (i = 0; i < ts_data->rx_num * ts_data->tx_num; i++) {
		ts_data->pFrame[i] = ts_data->pFrame[i] / 10;
	}

	fts_print_frame(ts_data, &min_value, &max_value);

out_testmode:
	ret = fts_write_reg(FACTORY_REG_NORMALIZE, normalize);
	if (ret < 0) {
		FTS_ERROR("restore normalize fail,ret=%d", ret);
	}

	ret = fts_write_reg(FACTORY_REG_FRE_LIST, fre);
	if (ret < 0) {
		FTS_ERROR("restore 0x0A fail,ret=%d", ret);
	}

	ret = fts_write_reg(FACTORY_REG_FIR, fir);
	if (ret < 0) {
		FTS_ERROR("restore 0xFB fail,ret=%d", ret);
	}

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d,%d", min_value, max_value);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "PANEL_DIFFER");
	FTS_INFO("%s", buff);
}

static void get_jitter_delta(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	u8 cmd = { 0 };
	u8 value = 0;
	int ret;
	int result = -1;
	int i = 0;
	u8 data[7] = {0};
	s16 min_of_min = 0;
	s16 max_of_min = 0;
	s16 min_of_max = 0;
	s16 max_of_max = 0;
	s16 min_of_avg = 0;
	s16 max_of_avg = 0;

	FTS_FUNC_ENTER();

	fts_enter_factory_mode();
	ret = fts_write_reg(0x06, 0x01);
	if (ret < 0) {
		FTS_ERROR("set reg06 fail,ret=%d", ret);
		goto OUT_JITTER_DELTA;
	}

	ret = fts_write_reg(0x10, 0x01);
	if (ret < 0) {
		FTS_ERROR("set reg10 fail,ret=%d", ret);
		goto OUT_JITTER_DELTA;
	}

	/*set 1000 frames*/
	ret = fts_write_reg(0x12, 100);
	if (ret < 0) {
		FTS_ERROR("set 1000 frames fail,ret=%d", ret);
		goto OUT_JITTER_DELTA;
	}

	ret = fts_write_reg(0x00, 0xC0);
	if (ret < 0) {
		FTS_ERROR("set 1000 frames fail,ret=%d", ret);
		goto OUT_JITTER_DELTA;
	}

	sec_delay(8000);
	for (i = 0; i < 100; i++) {
		fts_read_reg(0x11, &value);
		if (value == 0x01)
			break;
		sec_delay(100);
	}

	if (i >= 100) {
		FTS_ERROR("wait for finish fail\n");
		goto OUT_JITTER_DELTA;
	}

	cmd = 0x96;
	fts_read(&cmd, 1, data, 6);
	min_of_min = (0x80 & data[0]) ? (0 - (0x7F & data[0])) : (0x7F & data[0]);
	max_of_min = (0x80 & data[1]) ? (0 - (0x7F & data[1])) : (0x7F & data[1]);

	min_of_max = (0x80 & data[2]) ? (0 - (0x7F & data[2])) : (0x7F & data[2]);
	max_of_max = (0x80 & data[3]) ? (0 - (0x7F & data[3])) : (0x7F & data[3]);

	min_of_avg = (0x80 & data[4]) ? (0 - (0x7F & data[4])) : (0x7F & data[4]);
	max_of_avg = (0x80 & data[5]) ? (0 - (0x7F & data[5])) : (0x7F & data[5]);

	ts_data->pFrame[0] = min_of_min;
	ts_data->pFrame[1] = max_of_min;

	ts_data->pFrame[2] = min_of_max;
	ts_data->pFrame[3] = max_of_max;

	ts_data->pFrame[4] = min_of_avg;
	ts_data->pFrame[5] = max_of_avg;

	result = 0;

OUT_JITTER_DELTA:
	if (result < 0) {
		snprintf(buff, sizeof(buff), "NG");
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
			sec_cmd_set_cmd_result_all(sec, buff, "JITTER_DELTA_MIN");
			sec_cmd_set_cmd_result_all(sec, buff, "JITTER_DELTA_MAX");
			sec_cmd_set_cmd_result_all(sec, buff, "JITTER_DELTA_AVG");
		}
	} else {
		snprintf(buff, sizeof(buff), "%d,%d,%d,%d,%d,%d",
		min_of_min, max_of_min, min_of_max, max_of_max, min_of_avg, max_of_avg);
		sec->cmd_state = SEC_CMD_STATUS_OK;

		if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
			char buffer[SEC_CMD_STR_LEN] = { 0 };

			snprintf(buffer, sizeof(buffer), "%d,%d", min_of_min, max_of_min);
			sec_cmd_set_cmd_result_all(sec, buffer, "JITTER_DELTA_MIN");

			memset(buffer, 0x00, sizeof(buffer));
			snprintf(buffer, sizeof(buffer), "%d,%d", min_of_max, max_of_max);
			sec_cmd_set_cmd_result_all(sec, buffer, "JITTER_DELTA_MAX");

			memset(buffer, 0x00, sizeof(buffer));
			snprintf(buffer, sizeof(buffer), "%d,%d", min_of_avg, max_of_avg);
			sec_cmd_set_cmd_result_all(sec, buffer, "JITTER_DELTA_AVG");
		}
	}

	sec_cmd_set_cmd_result(sec, buff);
	FTS_INFO("%s", buff);

	fts_write_reg(0x10, 0x0);
	fts_write_reg(0x11, 0x0);
	fts_write_reg(0x06, 0x0);
}

static void get_noise(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	short min_value, max_value;
	u8 reg06_val = 0;
	u8 fir = 0;
	int byte_num = 0;
	min_value = max_value = 0;

	FTS_FUNC_ENTER();

	byte_num = 2 * (ts_data->rx_num * ts_data->tx_num);
	/* save origin value */
	ret = fts_read_reg(FACTORY_REG_DATA_SELECT, &reg06_val);
	if (ret < 0) {
		FTS_ERROR("read reg06 fail,ret=%d", ret);
		goto out;
	}
	FTS_INFO("reg06_val = [%d]", reg06_val);

	ret = fts_read_reg(FACTORY_REG_FIR, &fir);
	if (ret < 0) {
		FTS_ERROR("read fir error,ret=%d", ret);
		goto out;
	}
	FTS_INFO("fir = [%d]", fir);

	ret = fts_write_reg(FACTORY_REG_DATA_SELECT, 0x01);
	if (ret < 0) {
		FTS_ERROR("set reg06 fail,ret=%d", ret);
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_FIR, 0x01);
	if (ret < 0) {
		FTS_ERROR("set fir fail,ret=%d", ret);
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_FRAME_NUM, 0x64);
	if (ret < 0) {
		FTS_ERROR("set frame fail,ret=%d", ret);
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_MAX_DIFF, 0x01);
	if (ret < 0) {
		FTS_ERROR("write 0x1B fail,ret=%d", ret);
		goto out_testmode;
	}
	ret = fts_wait_test_done(DEVICE_MODE_ADDR, FACTORY_REG_START_SCAN, 20);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata scan");
		goto out_testmode;
	}

	ret = fts_write_reg(FACTORY_REG_LINE_ADDR, FACTORY_REG_RAWADDR_SET);
	if (ret < 0) {
		FTS_ERROR("failed to write rawdata addr setting");
		goto out_testmode;
	}

	FTS_RAW_INFO("%s", __func__);
	ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC, byte_num, ts_data->pFrame);
	if (ret < 0) {
		FTS_ERROR("failed to read noise");
		goto out_testmode;
	}

	fts_print_frame(ts_data, &min_value, &max_value);

out_testmode:
	/* set the origin value */
	ret = fts_write_reg(FACTORY_REG_DATA_SELECT, reg06_val);
	if (ret < 0) {
		FTS_ERROR("restore normalize fail,ret=%d", ret);
	}

	ret = fts_write_reg(FACTORY_REG_FIR, fir);
	if (ret < 0) {
		FTS_ERROR("restore 0xFB fail,ret=%d", ret);
	}

	ret = fts_write_reg(0x1b, 0x0);
	if (ret < 0) {
		FTS_ERROR("restore 0x1b fail,ret=%d", ret);
	}
out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d,%d", min_value, max_value);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "NOISE");
	FTS_INFO("%s", buff);
}

static void run_cs_delta_read_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	int ret = 0;
	short min_value = 0, max_value = 0;
	u8 reg06_val = 0;
	int byte_num = 0;
	char *buff;
	char temp[SEC_CMD_STR_LEN] = { 0 };
	int i, j;

	FTS_FUNC_ENTER();

	buff = kzalloc(ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN, GFP_KERNEL);

	if (!buff) {
		FTS_ERROR("failed to alloc allnode buff");
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	fts_write_reg(0xEE, 1);
	fts_enter_factory_mode();

	byte_num = 2 * (ts_data->rx_num * ts_data->tx_num);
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
	ret = read_mass_data(FACTORY_REG_RAWDATA_ADDR_MC_SC, byte_num, ts_data->pFrame);
	if (ret < 0) {
		FTS_ERROR("failed to read diff");
		goto out_testmode;
	}

	fts_print_frame(ts_data, &min_value, &max_value);

	for (i = 0; i < ts_data->rx_num; i++) {
		for (j = 0; j < ts_data->tx_num; j++) {
			snprintf(temp, CMD_RESULT_WORD_LEN, "%d,", ts_data->pFrame[i + (j * ts_data->rx_num)]);
			strlcat(buff, temp, ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN);
		}
	}

out_testmode:
	/* set the origin value */
	ret = fts_write_reg(FACTORY_REG_DATA_SELECT, reg06_val);
	if (ret < 0)
		FTS_ERROR("restore normalize fail,ret=%d", ret);

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else
		sec->cmd_state = SEC_CMD_STATUS_OK;

	sec_cmd_set_cmd_result(sec, buff);
	FTS_INFO("%s", buff);

	fts_enter_work_mode();
	kfree(buff);
}

extern int ft3519_pram_test_write_buf(u8 *buf, u32 len);
extern int ft3519_pram_test_ecc_cal(u32 saddr, u32 len);
extern int fts_fwupg_reset_in_boot(void);

static void get_pram_test(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	int ecc_host = 0;
	int ecc_tp = 0;
	u8 cmd[4] = { 0 };
	u8 val[5] = { 0 };
	u8 *pb_test_buf = ft3519_pram_test_file;
	u32 pb_test_len = (u32)sizeof(ft3519_pram_test_file);
	int result = 0;
	u8 mode_temp = 0;

	FTS_FUNC_ENTER();

	ret = fts_read_reg(DEVICE_MODE_ADDR, &mode_temp);
	if (ret < 0) {
		FTS_ERROR("failed to read mode,ret=%d", ret);
		goto out;
	}

	fts_irq_disable();

	ret = fts_enter_work_mode();
	if (ret < 0) {
		FTS_ERROR("failed to enter work mode,ret=%d", ret);
		goto test_reset;
	}

	//enter into boot
	ret = fts_write_reg(0xFC, 0xAA);
	if (ret < 0) {
		FTS_ERROR("write FC AA fails");
		goto test_reset;
	}
	sec_delay(10);
	ret = fts_write_reg(0xFC, 0x55);
	if (ret < 0) {
		FTS_ERROR("write FC 88 fails");
		goto test_reset;
	}

	sec_delay(80);
	cmd[0] = 0x55;
	ret = fts_write(cmd, 1);
	if (ret < 0) {
		FTS_ERROR("write 55 fails");
		goto test_reset;
	}

	cmd[0] = 0x90;
	ret = fts_read(cmd, 1, val, 3);
	if (ret < 0) {
		FTS_ERROR("read 90 fails");
		goto test_reset;
	}
	if (val[0] == 0x54 && val[1] == 0x52 && val[2] == 0xAA) {
		FTS_RAW_INFO("pram test enter into romboot success");
	} else {
		FTS_RAW_INFO("pram test enter into romboot fail");
		goto test_reset;
	}

	cmd[0] = 0x09;
	cmd[1] = 0x0A;
	ret = fts_write(cmd, 2);
	if (ret < 0) {
		FTS_ERROR("write (09 0A) cmd fail");
		goto test_reset;
	}
	sec_delay(2);

	ecc_host = ft3519_pram_test_write_buf(pb_test_buf, pb_test_len);
	if (ecc_host < 0) {
		FTS_ERROR( "write pramboot fail");
		goto test_reset;
	}

	ecc_tp = ft3519_pram_test_ecc_cal(0, pb_test_len);
	if (ecc_tp < 0) {
		FTS_ERROR( "read pramboot ecc fail");
		goto test_reset;
	}

	// remap pramboot
	cmd[0] = 0x08;
	ret = fts_write(cmd, 1);
	if (ret < 0) {
		FTS_ERROR("write start pram cmd fail");
		goto test_reset;
	}
	sec_delay(100);

	cmd[0] = 0x01;
	ret = fts_read(cmd, 1, val, 5);
	if (ret < 0) {
		FTS_ERROR("read pram test result fail");
		goto test_reset;
	}

	if (val[0] == 2) {
		FTS_INFO("pram test result %d, PASS", val[0]);
		result = 1;
	} else {
		FTS_INFO("pram test result %d, addr:0x%x%x%x%x NG", val[0], val[1], val[2], val[3], val[4]);
		result = 0;
	}

test_reset:
	ret = fts_fwupg_reset_in_boot();
	if (ret < 0) {
		FTS_ERROR("reset to normal boot fail");
	}
	sec_delay(200);

	ret = fts_wait_test_done(DEVICE_MODE_ADDR, mode_temp, 200);
	if (ret < 0) {
		FTS_ERROR("failed to recovery mode");
	}

	fts_irq_enable();

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "%d", result);
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "PRAM");
	FTS_RAW_INFO("%s : %s", __func__, buff);

}

static void get_int_test(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	int int_val_before = 0;
	int int_val_after = 0;
	int i = 0;
	bool int_test_result = false;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);

	FTS_FUNC_ENTER();

	for (i = 0; i < 3; i++) {
		ret = fts_write_reg(0x08, 1);
		if (ret < 0) {
			FTS_ERROR("read pram test result fail, ret=%d", ret);
			goto test_reset;
		}
		sec_delay(1);
		int_val_before = gpio_get_value(ts_data->pdata->irq_gpio);
		if (int_val_before < 0) {
			FTS_ERROR("read irq_gpio int_val_before fail, int_val_before=%d", int_val_before);
			goto test_reset;
		}

		ret = fts_write_reg(0x08, 1);
		if (ret < 0) {
			FTS_ERROR("read pram test result fail, ret=%d", ret);
			goto test_reset;
		}
		sec_delay(1);
		int_val_after = gpio_get_value(ts_data->pdata->irq_gpio);
		if (int_val_after < 0) {
			FTS_ERROR("read irq_gpio int_val_after fail, int_val_before=%d", int_val_before);
			goto test_reset;
		}

		if (int_val_before != int_val_after) {
			int_test_result = true;
			goto out;
		}
		sec_delay(1);
	}

test_reset:
	ret = fts_fwupg_reset_in_boot();
	if (ret < 0) {
		FTS_ERROR("failed to reset in boot,ret=%d", ret);
	}
	sec_delay(200);

out:
	if (!int_test_result) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "1:FAIL");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		snprintf(buff, sizeof(buff), "0");
	}

	sec_cmd_set_cmd_result(sec, buff);
	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		sec_cmd_set_cmd_result_all(sec, buff, "INT_GPIO");
	FTS_RAW_INFO("%s : %s", __func__, buff);
}

#define ID_G_SEC_SPEC_TEST_TYPE			0x90 //1:rawdata test 2:short test
#define ID_G_SEC_SPEC_TEST_RESULT		0x91 // 0:fail 1:Pass
#define ID_G_SEC_SPEC_TEST_THRESHOLD	0x92 //set threshold minL minH maxL maxH

enum fw_self_test_type {
	TEST_NONE = 0,
	RAWDATA_TEST,
	SHORT_TEST,
};

static int fts_fw_self_test_entry(int type, u8 cmd, u8 mode,
									int delayms, int min, int max)
{
	int ret = 0;
	u8 threshold[5] = {0};
	u8 result = 0;

	ret = fts_write_reg(ID_G_SEC_SPEC_TEST_TYPE, (u8)type);
	if (ret < 0) {
		FTS_ERROR("write test type fail ret = %d", ret);
		goto out;
	}

	threshold[0] = ID_G_SEC_SPEC_TEST_THRESHOLD;
	threshold[1] = (min >> 8) & 0xFF;
	threshold[2] = min & 0xFF;
	threshold[3] = (max >> 8) & 0xFF;
	threshold[4] = max & 0xFF;
	ret = fts_write(threshold, (u32)sizeof(threshold));
	if (ret < 0) {
		FTS_ERROR("set min value fail ret = %d", ret);
		goto out;
	}

	ret = fts_wait_test_done(cmd, mode, delayms);
	if (ret < 0) {
		FTS_ERROR("fail to start test");
		goto out;
	}

	ret = fts_read_reg(ID_G_SEC_SPEC_TEST_RESULT, &result);
	if (ret < 0) {
		FTS_ERROR("fail to read test result");
		goto out;
	}

out:
	if (result == 1) {
		FTS_INFO("firmware self test PASS");
		return 1;
	} else {
		FTS_INFO("firmware self test NG");
		return 0;
	}
}

static void run_trx_short_test(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ret = 0;
	char test[32];

	fts_enter_factory_mode();

	switch (sec->cmd_param[1]) {
	case RAWDATA_TEST:
		ret = fts_fw_self_test_entry(RAWDATA_TEST, DEVICE_MODE_ADDR,
								FACTORY_REG_START_SCAN, 20, 3500, 15000);
		break;
	case SHORT_TEST:
		ret = fts_fw_self_test_entry(SHORT_TEST, FACTROY_REG_SHORT_TEST_EN,
								FACTROY_REG_SHORT_CA, 500, 1200, 0);
		break;
	default:
		FTS_ERROR("unsupported param %d,%d", sec->cmd_param[0], sec->cmd_param[1]);
		sec->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		goto out;
	}

	if (sec->cmd_param[1])
		snprintf(test, sizeof(test), "TEST=%d,%d", sec->cmd_param[0], sec->cmd_param[1]);
	else
		snprintf(test, sizeof(test), "TEST=%d", sec->cmd_param[0]);

	if (ret) {
		sec->cmd_state = SEC_CMD_STATUS_OK;
		sec_input_result_pass_uevent(platform_of_cmd(sec), test);
		snprintf(buff, sizeof(buff), "OK");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		sec_input_result_fail_uevent(platform_of_cmd(sec), test);
		snprintf(buff, sizeof(buff), "NG");
	}

	sec_cmd_set_cmd_result(sec, buff);
	FTS_RAW_INFO("%s", buff);

out:
	fts_enter_work_mode();
	return;
}

static void increase_disassemble_count(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	int ret = 0;
	u16 cnt = 0;

	ret = fts_read_cnt_info(&cnt);
	if (ret < 0) {
		FTS_ERROR("nvm read error(%d)", ret);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	FTS_INFO("nvm read disassemble_count(%d)", cnt);

	if (cnt >= 0xFF)
		cnt = 0;

	if (cnt < 0xFE)
		cnt++;

	ret = fts_write_cnt_info(cnt);
	if (ret < 0) {
		FTS_ERROR("nvm write error(%d)", ret);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}
	sec->cmd_state = SEC_CMD_STATUS_OK;
}

static void get_disassemble_count(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	u16 cnt = 0;
	int ret = 0;

	ret = fts_read_cnt_info(&cnt);
	if (ret < 0) {
		FTS_ERROR("nvm read error(%d)", cnt);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	if (cnt >= 0xff) {
		FTS_ERROR("clear nvm disassemble count(%X)", cnt);
		cnt = 0;
		ret = fts_write_cnt_info(cnt);
		if (ret < 0) {
			FTS_ERROR("nvm write error(%d)", ret);
		}
	}

	FTS_INFO("nvm disassemble count(%d)", cnt);

	snprintf(buff, sizeof(buff), "%d", cnt);
	sec->cmd_state = SEC_CMD_STATUS_OK;
	sec_cmd_set_cmd_result(sec, buff);
}

static void run_allnode_data(void *device_data, int test_type)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char temp[SEC_CMD_STR_LEN] = { 0 };
	char *buff;
	int i;
	int data_num = 0;

	fts_enter_factory_mode();

	FTS_INFO("test_type:%d", test_type);

	switch (test_type) {
	case ALL_NODE_TYPE_SHORT:
		get_short(sec);
		data_num = ts_data->tx_num + ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_SCAP_CB:
		get_scap_cb(sec);
		data_num = ts_data->tx_num + ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_SCAP_RAWDATA:
		get_scap_rawdata(sec);
		data_num = ts_data->tx_num + ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_RAWDATA:
		get_rawdata(sec);
		data_num = ts_data->tx_num * ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_PANEL_DIFFER:
		get_panel_differ(sec);
		data_num = ts_data->tx_num * ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_NOISE:
		get_noise(sec);
		data_num = ts_data->tx_num * ts_data->rx_num;
		break;
	case ALL_NODE_TYPE_PRAM:
		data_num = 0;
		get_pram_test(sec);
		break;
	case ALL_NODE_TYPE_INT:
		get_int_test(sec);
		break;
	case ALL_NODE_TYPE_DELTA_JITTER:
		get_jitter_delta(sec);
		data_num = 6;
		break;
	default:
		FTS_ERROR("test type is not supported %d", test_type);
		break;
	}

	fts_enter_work_mode();

	sec_cmd_set_default_result(sec);

	if (sec->cmd_state == SEC_CMD_STATUS_FAIL) {
		FTS_ERROR("failed to test");
		return;
	}

	buff = kzalloc(ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN, GFP_KERNEL);
	if (!buff) {
		FTS_ERROR("failed to alloc allnode buff");
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	for (i = 0; i < data_num; i++) {
		snprintf(temp, CMD_RESULT_WORD_LEN, "%d,", ts_data->pFrame[i]);
		strlcat(buff, temp, ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN);
	}

	sec->cmd_state = SEC_CMD_STATUS_OK;
	sec_cmd_set_cmd_result(sec, buff);
	FTS_INFO("%s", buff);

	kfree(buff);
}

static void run_short_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_SHORT);
}

static void run_cb_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_SCAP_CB);
}

static void run_scap_rawdata_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_SCAP_RAWDATA);
}

static void run_rawdata_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_RAWDATA);
}

static void run_panel_differ_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_PANEL_DIFFER);
}


static void run_noise_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_NOISE);
}


static void run_jitter_delta_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_DELTA_JITTER);
}



static void run_pram_test_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_PRAM);
}

static void run_int_test_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	FTS_FUNC_ENTER();
	run_allnode_data(sec, ALL_NODE_TYPE_INT);
}

static void get_gap_data(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts = (struct fts_ts_data *)vendor_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int ii;
	int node_gap_tx = 0;
	int node_gap_rx = 0;
	int tx_max = 0;
	int rx_max = 0;

	for (ii = 0; ii < (ts->rx_num * ts->tx_num); ii++) {
		if ((ii + 1) % (ts->rx_num) != 0) {
			if (ts->pFrame[ii] > ts->pFrame[ii + 1])
				node_gap_tx = 100 - (ts->pFrame[ii + 1] * 100 / ts->pFrame[ii]);
			else
				node_gap_tx = 100 - (ts->pFrame[ii] * 100 / ts->pFrame[ii + 1]);
			tx_max = max(tx_max, node_gap_tx);
		}

		if (ii < (ts->tx_num - 1) * ts->rx_num) {
			if (ts->pFrame[ii] > ts->pFrame[ii + ts->rx_num])
				node_gap_rx = 100 - (ts->pFrame[ii + ts->rx_num] * 100 / ts->pFrame[ii]);
			else
				node_gap_rx = 100 - (ts->pFrame[ii] * 100 / ts->pFrame[ii + ts->rx_num]);
			rx_max = max(rx_max, node_gap_rx);
		}
	}

	if (sec->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING) {
		snprintf(buff, sizeof(buff), "%d,%d", 0, tx_max);
		sec_cmd_set_cmd_result_all(sec, buff, "RAWDATA_GAP_X");
		snprintf(buff, sizeof(buff), "%d,%d", 0, rx_max);
		sec_cmd_set_cmd_result_all(sec, buff, "RAWDATA_GAP_Y");
	}

	sec->cmd_state = SEC_CMD_STATUS_OK;
}

static void run_gap_data_x_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	char *buff = NULL;
	int ii;
	int node_gap = 0;
	char temp[SEC_CMD_STR_LEN] = { 0 };

	buff = kzalloc(ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN, GFP_KERNEL);
	if (!buff)
		return;

	for (ii = 0; ii < (ts_data->rx_num * ts_data->tx_num); ii++) {
		if ((ii + 1) % (ts_data->rx_num) != 0) {
			if (ts_data->pFrame[ii] > ts_data->pFrame[ii + 1])
				node_gap = 100 - (ts_data->pFrame[ii + 1] * 100 / ts_data->pFrame[ii]);
			else
				node_gap = 100 - (ts_data->pFrame[ii] * 100 / ts_data->pFrame[ii + 1]);

			snprintf(temp, CMD_RESULT_WORD_LEN, "%d,", node_gap);
			strlcat(buff, temp, ts_data->tx_num * ts_data->rx_num * CMD_RESULT_WORD_LEN);
			memset(temp, 0x00, SEC_CMD_STR_LEN);
		}
	}

	sec_cmd_set_cmd_result(sec, buff);
	sec->cmd_state = SEC_CMD_STATUS_OK;
	kfree(buff);
}

static void run_gap_data_y_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts = (struct fts_ts_data *)vendor_of_cmd(sec);
	char *buff = NULL;
	int ii;
	int node_gap = 0;
	char temp[SEC_CMD_STR_LEN] = { 0 };

	buff = kzalloc(ts->tx_num * ts->rx_num * CMD_RESULT_WORD_LEN, GFP_KERNEL);
	if (!buff)
		return;

	for (ii = 0; ii < (ts->rx_num * ts->tx_num); ii++) {
		if (ii < (ts->tx_num - 1) * ts->rx_num) {
			if (ts->pFrame[ii] > ts->pFrame[ii + ts->rx_num])
				node_gap = 100 - (ts->pFrame[ii + ts->rx_num] * 100 / ts->pFrame[ii]);
			else
				node_gap = 100 - (ts->pFrame[ii] * 100 / ts->pFrame[ii + ts->rx_num]);

			snprintf(temp, CMD_RESULT_WORD_LEN, "%d,", node_gap);
			strlcat(buff, temp, ts->tx_num * ts->rx_num * CMD_RESULT_WORD_LEN);
			memset(temp, 0x00, SEC_CMD_STR_LEN);
		}
	}

	sec_cmd_set_cmd_result(sec, buff);
	sec->cmd_state = SEC_CMD_STATUS_OK;
	kfree(buff);
}

static void factory_cmd_result_all_imagetest(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);

	sec->item_count = 0;

	memset(sec->cmd_result_all, 0x00, SEC_CMD_RESULT_STR_LEN);
	sec->cmd_all_factory_state = SEC_CMD_STATUS_RUNNING;

	mutex_lock(&ts_data->device_lock);

	fts_enter_factory_mode();
	get_jitter_delta(sec);
	fts_enter_work_mode();

	sec->cmd_all_factory_state = SEC_CMD_STATUS_OK;
	mutex_unlock(&ts_data->device_lock);

	FTS_RAW_INFO("%d%s", sec->item_count, sec->cmd_result_all);
}

static void factory_cmd_result_all(void *device_data, enum sec_cmd_common cmd_common, int value)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);

	mutex_lock(&ts_data->device_lock);

	fts_enter_factory_mode();

	get_noise(sec);
	get_rawdata(sec);
	get_gap_data(sec);
	get_scap_cb(sec);
	get_scap_rawdata(sec);
	get_short(sec);
	get_panel_differ(sec);
	get_pram_test(sec);
	get_int_test(sec);

	fts_enter_work_mode();

	mutex_unlock(&ts_data->device_lock);
}

static void run_snr_non_touched(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	int ret = 0, i;
	u8 status = 0;

	FTS_FUNC_ENTER();

	if (sec->cmd_param[0] <= 0 || sec->cmd_param[0] > 1000) {
		FTS_ERROR("invalid param %d", sec->cmd_param[0]);
		ret = -EINVAL;
		goto out;
	}

	ret = fts_write_reg(FTS_REG_CODE_BANK_MODE, 1);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 1, ret=%d", ret);
		goto out;
	}

	sec_delay(50);

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		goto out;
	}

	ret = fts_write_reg(FTS_REG_SNR_FRAME_COUNT_H, (sec->cmd_param[0] >> 8) & 0xFF);
	if (ret < 0) {
		FTS_ERROR("failed to write snr frame count High, ret=%d", ret);
		goto out_mode;
	}

	ret = fts_write_reg(FTS_REG_SNR_FRAME_COUNT_L, sec->cmd_param[0] & 0xFF);
	if (ret < 0) {
		FTS_ERROR("failed to write snr frame count Low, ret=%d", ret);
		goto out_mode;
	}

	FTS_INFO("test start");
	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		goto out;
	}

	ret = fts_write_reg(FTS_REG_POWER_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write power mode 0, ret=%d", ret);
		goto out_mode;
	}

	ret = fts_write_reg(FTS_REG_SNR_NON_TOUCHED_TEST, 1);
	if (ret < 0) {
		FTS_ERROR("failed to start snr non touched test, ret=%d", ret);
		goto out_mode;
	}

	sec_delay(8 * sec->cmd_param[0]);

	for (i = 0; i < 50; i++) {
		ret = fts_read_reg(FTS_REG_SNR_NON_TOUCHED_TEST, &status);
		if (ret < 0) {
			FTS_ERROR("failed to read snr test status, ret=%d", ret);
			goto out_mode;
		}

		if (status == 0)
			break;

		sec_delay(100);
	}

	if (i == 50) {
		FTS_ERROR("test timeout, status=0x%02X", status);
		ret = -EIO;
		goto out_mode;
	}

out_mode:
	if (fts_write_reg(FTS_REG_CODE_BANK_MODE, 0) < 0)
		FTS_ERROR("failed to write bank mode 0");

	sec_delay(500);
out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
	}
	FTS_INFO("%d", ret);
}

static void run_snr_touched(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[27 * 10] = { 0 };
	int ret = 0, i;
	u8 status = 0, cmd;
	u8 status2 = 0;
	u8 rbuff[27 * 2] = { 0 };
	short average[9] = { 0 };
	short snr1[9] = { 0 };
	short snr2[9] = { 0 };

	FTS_FUNC_ENTER();

	if (sec->cmd_param[0] <= 0 || sec->cmd_param[0] > 1000) {
		FTS_ERROR("invalid param %d", sec->cmd_param[0]);
		ret = -EINVAL;
		goto out;
	}

	ret = fts_write_reg(FTS_REG_CODE_BANK_MODE, 1);
	if (ret < 0) {
		FTS_ERROR("failed to write FTS_REG_CODE_BANK_MODE, ret=%d", ret);
		goto out;
	}

	sec_delay(50);

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		goto out;
	}

	FTS_INFO("test start");
	ret = fts_write_reg(FTS_REG_SNR_TOUCHED_TEST, 1);
	if (ret < 0) {
		FTS_ERROR("failed to start snr non touched test, ret=%d", ret);
		goto out_mode;
	}

	sec_delay(8 * sec->cmd_param[0]);

	for (i = 0; i < 50; i++) {
		ret = fts_read_reg(FTS_REG_SNR_TEST_STATUS, &status);
		if (ret < 0) {
			FTS_ERROR("failed to read snr test status, ret=%d", ret);
			goto out_mode;
		}

		ret = fts_read_reg(FTS_REG_SNR_TOUCHED_TEST, &status2);
		if (ret < 0) {
			FTS_ERROR("failed to read snr test status, ret=%d", ret);
			goto out_mode;
		}

		if (status == TEST_RETVAL_AA && status2 == 0)
			break;

		sec_delay(100);
	}

	if (i == 50) {
		FTS_ERROR("test timeout, status=0x%02X", status);
		ret = -EIO;
		goto out_mode;
	}

	ret = fts_write_reg(FTS_REG_SNR_BUFF_COUNTER, 0);
	if (ret < 0) {
		FTS_ERROR("failed to start snr non touched test, ret=%d", ret);
		goto out_mode;
	}

	cmd = FTS_REG_SNR_TEST_RESULT1;
	ret = fts_read(&cmd, 1, rbuff, 54);
	if (ret < 0) {
		FTS_ERROR("failed to read snr test result1, ret=%d", ret);
		goto out_mode;
	}

	for (i = 0; i < 9; i++) {
		char temp[3 * 10] = { 0 };

		average[i] = rbuff[i * 6] << 8 | rbuff[(i * 6) + 1];
		snr1[i] = rbuff[(i * 6) + 2] << 8 | rbuff[(i * 6) + 3];
		snr2[i] = rbuff[(i * 6) + 4] << 8 | rbuff[(i * 6) + 5];
		snprintf(temp, sizeof(temp), "%d,%d,%d%s",
				average[i], snr1[i], snr2[i], (i < 8) ? "," : "");
		strlcat(buff, temp, sizeof(buff));
	}

out_mode:
	if (fts_write_reg(FTS_REG_CODE_BANK_MODE, 0) < 0)
		FTS_ERROR("failed to write bank mode 0");

	sec_delay(500);

out:
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		snprintf(buff, sizeof(buff), "NG");
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
	}

	sec_cmd_set_cmd_result(sec, buff);
	FTS_INFO("%s", buff);
}

static void run_prox_intensity_read_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	char buff[27 * 10] = { 0 };
	u16 THD_X = 0;
	short SUM_X = 0;
	u8 cmd = 0;
	u8 val[4] = {0};
	int ret = 0;

	FTS_FUNC_ENTER();

	cmd = FTS_PROX_TOUCH_SENS;
	ret = fts_read(&cmd, 1, val, 4);
	if (ret < 0) {
		FTS_ERROR("failed to read snr test result1, ret=%d", ret);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	THD_X = (val[0] << 8) + val[1];
	SUM_X = (val[2] << 8) + val[3];
	snprintf(buff, sizeof(buff), "SUM_X:%d THD_X:%d", SUM_X, THD_X);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	sec_cmd_set_cmd_result(sec, buff);
	FTS_INFO("%s", buff);
}

static void get_crc_check(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);
	int ret = 0;
	u8 rbuff = 0;
	u16 crc = 0, crc_r = 0;
	u32 crc_result = 0;

	mutex_lock(&ts_data->device_lock);

	sec_delay(200);

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		mutex_unlock(&ts_data->device_lock);
		return;
	}

	ret = fts_read_reg(FTS_REG_CRC_H, &rbuff);
	if (ret < 0) {
		FTS_ERROR("failed to read crc H, ret=%d", ret);
		goto out;
	}
	crc |= rbuff << 8;

	ret = fts_read_reg(FTS_REG_CRC_L, &rbuff);
	if (ret < 0) {
		FTS_ERROR("failed to read crc L, ret=%d", ret);
		goto out;
	}
	crc |= rbuff;

	ret = fts_read_reg(FTS_REG_CRC_REVERT_H, &rbuff);
	if (ret < 0) {
		FTS_ERROR("failed to read crc_r H, ret=%d", ret);
		goto out;
	}
	crc_r |= rbuff << 8;

	ret = fts_read_reg(FTS_REG_CRC_REVERT_L, &rbuff);
	if (ret < 0) {
		FTS_ERROR("failed to read crc_r L, ret=%d", ret);
		goto out;
	}
	crc_r |= rbuff;

	crc_result = crc | crc_r;
	FTS_INFO("crc:0x%04X, crc_r:0x%04X, result:0x%04X", crc, crc_r, crc_result);

	if (crc_result == 0xFFFF)
		ret = 0;
	else
		ret = -EIO;

out:
	mutex_unlock(&ts_data->device_lock);

	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
	} else {
		sec->cmd_state = SEC_CMD_STATUS_OK;
	}

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		return;
	}

	FTS_INFO("%d", ret);
}

int fts_set_refresh_rate(struct fts_ts_data *ts_data)
{
	int ret;
	u8 cmd;

	if (ts_data->pdata->mode.type.refresh_rate)
		cmd = 0x12;
	else
		cmd = 0x0c;

	ret = fts_write_reg(FTS_REG_REFRESH_RATE, cmd);

	if (ret < 0)
		FTS_ERROR("failed to set refresh rate[%d]", ts_data->pdata->mode.type.refresh_rate);
	else
		FTS_INFO("set refresh rate[%d] success", ts_data->pdata->mode.type.refresh_rate);

	return ret;
}

int fts_write_grip_data(u8 *reg_addr, u8 *data, int data_size)
{
	int ret, i = 0;

	for (i = 0; i < data_size; i++) {
		ret = fts_write_reg(reg_addr[i], data[i]);
		if (ret < 0) {
			FTS_ERROR("failed to write 0x%02X 0x%02X", reg_addr[i], data[i]);
			return ret;
		}
	}

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
		return ret;
	}

	return ret;
}

static void fts_set_grip_data_to_ic(struct fts_ts_data *ts, u8 flag)
{
	int ret, data_size = 0;
	u8 regAddr[9] = { 0 };
	u8 data[9] = { 0 };

	if (atomic_read(&ts->pdata->power_state) == SEC_INPUT_STATE_POWER_OFF) {
		FTS_INFO("ic is off now, skip 0x%02X", flag);
		return;
	}

	FTS_INFO("flag: 0x%02X (clr,lan,nor,edg,han)\n", flag);

	if (flag & G_SET_EDGE_HANDLER) {
		FTS_INFO("set edge handler");

		ret = fts_write_reg(FTS_REG_BANK_MODE, 1);
		if (ret < 0) {
			FTS_ERROR("failed to write bank mode 1, ret=%d", ret);
			return;
		}

		memset(regAddr, 0x00, 9);
		memset(data, 0x00, 9);
		regAddr[0] = FTS_REG_EDGE_HANDLER;
		regAddr[1] = FTS_REG_EDGE_HANDLER_DIRECTION;
		regAddr[2] = FTS_REG_EDGE_HANDLER_UPPER_H;
		regAddr[3] = FTS_REG_EDGE_HANDLER_UPPER_L;
		regAddr[4] = FTS_REG_EDGE_HANDLER_LOWER_H;
		regAddr[5] = FTS_REG_EDGE_HANDLER_LOWER_L;

		data[0] = 0x00;
		if (ts->pdata->grip_data.edgehandler_direction == 0) {
			data[1] = 0;
			data[2] = 0;
			data[3] = 0;
			data[4] = 0;
			data[5] = 0;
		} else {
			data[1] = ts->pdata->grip_data.edgehandler_direction & 0xFF;
			data[2] = (ts->pdata->grip_data.edgehandler_start_y >> 8) & 0xFF;
			data[3] = ts->pdata->grip_data.edgehandler_start_y & 0xFF;
			data[4] = (ts->pdata->grip_data.edgehandler_end_y >> 8) & 0xFF;
			data[5] = ts->pdata->grip_data.edgehandler_end_y & 0xFF;
		}
		data_size = 6;
		if (fts_write_grip_data(regAddr, data, data_size) < 0)
			return;
	}

	if (flag & G_SET_NORMAL_MODE) {
		FTS_INFO("set portrait mode");

		ret = fts_write_reg(FTS_REG_BANK_MODE, 1);
		if (ret < 0) {
			FTS_ERROR("failed to write bank mode 1, ret=%d", ret);
			return;
		}

		memset(regAddr, 0x00, 9);
		memset(data, 0x00, 9);
		regAddr[0] = FTS_REG_GRIP_MODE;
		regAddr[1] = FTS_REG_GRIP_PORTRAIT_MODE;
		regAddr[2] = FTS_REG_GRIP_PORTRAIT_GRIP_ZONE;
		regAddr[3] = FTS_REG_GRIP_PORTRAIT_REJECT_UPPER;
		regAddr[4] = FTS_REG_GRIP_PORTRAIT_REJECT_LOWER;
		regAddr[5] = FTS_REG_GRIP_PORTRAIT_REJECT_Y_H;
		regAddr[6] = FTS_REG_GRIP_PORTRAIT_REJECT_Y_L;

		data[0] = 0x01;
		data[1] = 0x01;
		data[2] = ts->pdata->grip_data.edge_range & 0xFF;
		data[3] = ts->pdata->grip_data.deadzone_up_x & 0xFF;
		data[4] = ts->pdata->grip_data.deadzone_dn_x & 0xFF;
		data[5] = (ts->pdata->grip_data.deadzone_y >> 8) & 0xFF;
		data[6] = ts->pdata->grip_data.deadzone_y & 0xFF;

		data_size = 7;
		if (fts_write_grip_data(regAddr, data, data_size) < 0)
			return;
 	}

	if (flag & G_SET_LANDSCAPE_MODE) {
		FTS_INFO("set landscape mode");

		ret = fts_write_reg(FTS_REG_BANK_MODE, 2);
		if (ret < 0) {
			FTS_ERROR("failed to write bank mode 2, ret=%d", ret);
			return;
		}

		memset(regAddr, 0x00, 9);
		memset(data, 0x00, 9);
		regAddr[0] = FTS_REG_GRIP_MODE;
		regAddr[1] = FTS_REG_GRIP_LANDSCAPE_MODE;
		regAddr[2] = FTS_REG_GRIP_LANDSCAPE_ENABLE;
		regAddr[3] = FTS_REG_GRIP_LANDSCAPE_GRIP_ZONE;
		regAddr[4] = FTS_REG_GRIP_LANDSCAPE_REJECT_ZONE;
		regAddr[5] = FTS_REG_GRIP_LANDSCAPE_REJECT_TOP;
		regAddr[6] = FTS_REG_GRIP_LANDSCAPE_REJECT_BOTTOM;
		regAddr[7] = FTS_REG_GRIP_LANDSCAPE_GRIP_TOP;
		regAddr[8] = FTS_REG_GRIP_LANDSCAPE_GRIP_BOTTOM;

		data[0] = 0x02;
		data[1] = 0x02;
		data[2] = ts->pdata->grip_data.landscape_mode & 0xFF;
		data[3] = ts->pdata->grip_data.landscape_edge & 0xFF;
		data[4] = ts->pdata->grip_data.landscape_deadzone & 0xFF;
		data[5] = ts->pdata->grip_data.landscape_top_deadzone & 0xFF;
		data[6] = ts->pdata->grip_data.landscape_bottom_deadzone & 0xFF;
		data[7] = ts->pdata->grip_data.landscape_top_gripzone & 0xFF;
		data[8] = ts->pdata->grip_data.landscape_bottom_gripzone & 0xFF;

		data_size = 9;
		if (fts_write_grip_data(regAddr, data, data_size) < 0)
			return;
 	}

	if (flag & G_CLR_LANDSCAPE_MODE) {
		FTS_INFO("clear landscape mode");

		ret = fts_write_reg(FTS_REG_BANK_MODE, 2);
		if (ret < 0) {
			FTS_ERROR("failed to write bank mode 2, ret=%d", ret);
			return;
		}

		memset(regAddr, 0x00, 9);
		memset(data, 0x00, 9);
		regAddr[0] = FTS_REG_GRIP_MODE;
		regAddr[1] = FTS_REG_GRIP_LANDSCAPE_MODE;
		regAddr[2] = FTS_REG_GRIP_LANDSCAPE_ENABLE;

		data[0] = 0x01;
		data[1] = 0x02;
		data[2] = ts->pdata->grip_data.landscape_mode & 0xFF;
		data_size = 3;
		if (fts_write_grip_data(regAddr, data, data_size) < 0)
			return;
	}
}

int fts_set_aod_rect(struct fts_ts_data *ts_data)
{
	u8 data[10] = { 0 };
	int ret, i;

	FTS_INFO("w:%d, h:%d, x:%d, y:%d",
		ts_data->pdata->aod_data.rect_data[0], ts_data->pdata->aod_data.rect_data[1],
		ts_data->pdata->aod_data.rect_data[2], ts_data->pdata->aod_data.rect_data[3]);

	for (i = 0; i < 4; i++) {
		data[i * 2 + 1] = (ts_data->pdata->aod_data.rect_data[i] >> 8) & 0xFF;
		data[i * 2 + 2] = ts_data->pdata->aod_data.rect_data[i] & 0xFF;
	}

	data[0] = FTS_REG_AOD_RECT;
	ret = fts_write(data, 9);
	if (ret < 0)
		FTS_ERROR("Failed to write");

	return ret;
}

static void fts_set_mode(void *sec_data, enum sec_cmd_common cmd_common, int value) {
	struct sec_cmd_data *sec = (struct sec_cmd_data *)sec_data;
	struct fts_ts_data *ts = (struct fts_ts_data *)vendor_of_cmd(sec);
	u8 addr;
	int ret;

	SEC_NULL_RETURN(sec);
	SEC_NULL_RETURN(ts);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	switch (cmd_common) {
	case SEC_COMMON_AOD:
		addr = FTS_REG_AOD_EN;
		break;
	case SEC_COMMON_AOT:
		addr = FTS_REG_DOUBLETAP_TO_WAKEUP_EN;
		break;
	case SEC_COMMON_COVER:
		addr = FTS_REG_COVER_MODE_EN;
		break;
	case SEC_COMMON_GLOVE:
		addr = FTS_REG_GLOVE_MODE_EN;
		break;
	case SEC_COMMON_SPAY:
		addr = FTS_REG_SPAY_EN;
		break;
	case SEC_COMMON_DEADZONE:
		addr = FTS_REG_TEST_MODE;
		value = !value;
		break;
	case SEC_COMMON_SINGLE_TAP:
		addr = FTS_REG_SINGLETAP_EN;
		break;
	case SEC_COMMON_SIP:
		addr = FTS_REG_SIP_MODE;
		break;
	case SEC_COMMON_POCKET:
		addr = FTS_REG_POCKET_MODE;
		break;
	case SEC_COMMON_EAR_DETECT:
		addr = FTS_REG_PROXIMITY_MODE;
		ts->hover_event = 0xFF;
		break;
	case SEC_COMMON_GAME:
		addr = FTS_REG_GAME_MODE;
		break;
	case SEC_COMMON_SNOTE:
		addr = FTS_REG_NOTE_MODE;
	break;

	case SEC_COMMON_FOD:
		ts->fod_mode = (ts->pdata->fod_data.press_prop << 1) | value;
		FTS_INFO("fod_mode = %x", ts->fod_mode);
		if (fts_write_reg(FTS_REG_FOD_MODE, ts->fod_mode) < 0) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
			input_err(true, ts->dev, "%s: failed to write mode:%d \n", __func__, cmd_common);
			return;
		}
		if (!(ts->fod_mode & 0x01)) {
			ts->fod_state = 2;
		}
		return;
	case SEC_COMMON_FOD_RECT:
		if (fts_set_fod_rect(ts) < 0) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
		}
		return;

	case SEC_COMMON_GRIP:
		mutex_lock(&ts->device_lock);
		fts_set_grip_data_to_ic(ts, ts->pdata->mode.type.grip);
		mutex_unlock(&ts->device_lock);
		return;

	case SEC_COMMON_AOD_RECT:
		if (fts_set_aod_rect(ts) < 0) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
		}
		return;

	case SEC_COMMON_REFRESH_RATE:
		if (fts_set_refresh_rate(ts) < 0) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
		}
		return;

	case SEC_COMMON_FW_VER_IC:
		if (fts_get_fw_ver(ts) < 0) {
			sec->cmd_state = SEC_CMD_STATUS_FAIL;
		}
		return;

	default:
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		input_err(true, ts->dev, "%s: invalid cmd_common:%d \n", __func__, cmd_common);
		return;
	}

	ret = fts_write_reg(addr, value);
	if (ret < 0) {
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		input_err(true, ts->dev, "%s: failed to write cmd_common:%d \n", __func__, cmd_common);
	}
}

static void fix_active_mode(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	u8 enable;
	int ret;

	if (sec->cmd_param[0] != 0 && sec->cmd_param[0] != 1) {
		FTS_ERROR("cmd_param is wrong %d", sec->cmd_param[0]);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	enable = sec->cmd_param[0] & 0xFF;

	ret = fts_write_reg(0xB7, enable);
	if (ret < 0) {
		FTS_ERROR("failed to write always active mode %d", enable);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	FTS_INFO("%s", enable ? "on" : "off");
	sec->cmd_state = SEC_CMD_STATUS_OK;
}

void fts_set_scan_off(bool scan_off)
{
	int ret;
	u8 cmd;

	if (scan_off)
		cmd = FTS_REG_POWER_MODE_SCAN_OFF;
	else
		cmd = 0x00;

	FTS_INFO("scan %s", scan_off ? "off" : "on");

	ret = fts_write_reg(FTS_REG_POWER_MODE, cmd);
	if (ret < 0)
		FTS_ERROR("failed to write scan off");
}

static void scan_block(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;

	if (sec->cmd_param[0] != 0 && sec->cmd_param[0] != 1) {
		FTS_ERROR("cmd_param is wrong %d", sec->cmd_param[0]);
		sec->cmd_state = SEC_CMD_STATUS_FAIL;
		return;
	}

	FTS_INFO("%s", sec->cmd_param[0] ? "block" : "unblock");
#if 0
	fts_set_scan_off(sec->cmd_param[0]);
#endif

	sec->cmd_state = SEC_CMD_STATUS_OK;
}

static struct sec_cmd sec_cmds[] = {
	{SEC_CMD_COMMON_H("refresh_rate_mode", SEC_COMMON_REFRESH_RATE, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("fod_enable", SEC_COMMON_FOD, fts_set_mode, CHECK_ALL, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("fod_lp_mode", SEC_COMMON_FOD_LP, NULL, CHECK_ALL, EXIT_RESULT),},
	{SEC_CMD_COMMON("set_fod_rect", SEC_COMMON_FOD_RECT, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("aot_enable", SEC_COMMON_AOT, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("aod_enable", SEC_COMMON_AOD, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("spay_enable", SEC_COMMON_SPAY, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("glove_mode", SEC_COMMON_GLOVE, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("set_grip_data", SEC_COMMON_GRIP, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("clear_cover_mode", SEC_COMMON_COVER, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("dead_zone_enable", SEC_COMMON_DEADZONE, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("singletap_enable", SEC_COMMON_SINGLE_TAP, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("set_aod_rect", SEC_COMMON_AOD_RECT, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("debug", SEC_COMMON_DEBUG, NULL, CHECK_ALL, EXIT_RESULT),},
	{SEC_CMD_COMMON("set_sip_mode", SEC_COMMON_SIP, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("pocket_mode_enable", SEC_COMMON_POCKET, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("ear_detect_enable", SEC_COMMON_EAR_DETECT, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON_H("set_game_mode", SEC_COMMON_GAME, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_COMMON("set_note_mode", SEC_COMMON_SNOTE, fts_set_mode, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD("fw_update", fw_update, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_fw_ver_ic", SEC_COMMON_FW_VER_IC, fts_set_mode, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_fw_ver_bin", SEC_COMMON_FW_VER_BIN, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_chip_vendor", SEC_COMMON_VENDOR_NAME, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_chip_name", SEC_COMMON_IC_NAME, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_x_num", SEC_COMMON_GET_X, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_COMMON("get_y_num", SEC_COMMON_GET_Y, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD("get_short", get_short, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_short_all", run_short_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_cb", get_scap_cb, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_cb_all", run_cb_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_scap_rawdata", get_scap_rawdata, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_scap_rawdata_all", run_scap_rawdata_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_rawdata", get_rawdata, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_rawdata_all", run_rawdata_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_panel_diff", get_panel_differ, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_panel_diff_all", run_panel_differ_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_gap_data_x_all", run_gap_data_x_all, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD("run_gap_data_y_all", run_gap_data_y_all, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD("get_noise", get_noise, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_noise_all", run_noise_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_jitter_delta_test", run_jitter_delta_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_pram_test", get_pram_test, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_int_test", get_int_test, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_int_test_all", run_int_test_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_pram_test_all", run_pram_test_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_snr_non_touched", run_snr_non_touched, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_snr_touched", run_snr_touched, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_cs_delta_read_all", run_cs_delta_read_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_cs_raw_read_all", run_rawdata_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_trx_short_test", run_trx_short_test, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("run_prox_intensity_read_all", run_prox_intensity_read_all, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("increase_disassemble_count", increase_disassemble_count, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_disassemble_count", get_disassemble_count, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("get_crc_check", get_crc_check, NULL, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD_COMMON("factory_cmd_result_all", SEC_COMMON_FACTORY_CMD_RESULT_ALL, factory_cmd_result_all, CHECK_ON_LP, WAIT_RESULT),},
	{SEC_CMD("factory_cmd_result_all_imagetest", factory_cmd_result_all_imagetest, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_H("fix_active_mode", fix_active_mode, NULL, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD_H("scan_block", scan_block, NULL, CHECK_ON_LP, EXIT_RESULT),},
	{SEC_CMD("get_avt_info", sec_cmd_get_avt_info, NULL, CHECK_ALL, WAIT_RESULT),},
	{SEC_CMD_COMMON("not_support_cmd", SEC_COMMON_NOT_SUPPORT, NULL, CHECK_ALL, EXIT_RESULT),},
};

void fts_run_rawdata_all(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct fts_ts_data *ts_data = (struct fts_ts_data *)vendor_of_cmd(sec);

	mutex_lock(&ts_data->device_lock);

	fts_enter_factory_mode();

	get_rawdata(device_data);
	get_int_test(device_data);
	get_short(device_data);
	get_panel_differ(device_data);
	get_scap_rawdata(device_data);
	get_pram_test(device_data);

	fts_enter_work_mode();
	mutex_unlock(&ts_data->device_lock);
}

static int fts_sec_factory_test_init(struct fts_ts_data *ts_data)
{
	int ret = 0;
	u8 rbuf;

	ret = fts_write_reg(FTS_REG_BANK_MODE, 0);
	if (ret < 0) {
		FTS_ERROR("failed to write bank mode 0, ret=%d", ret);
	}
	ret = fts_read_reg(FTS_REG_TX_NUM, &rbuf);
	if (ret < 0) {
		FTS_ERROR("get tx_num fail");
		ts_data->tx_num = TX_NUM_MAX;
	} else {
		if (rbuf <= TX_NUM_MAX && rbuf > 0)
			ts_data->tx_num = rbuf;
		else
			ts_data->tx_num = TX_NUM_MAX;
	}

	ret = fts_read_reg(FTS_REG_RX_NUM, &rbuf);
	if (ret < 0) {
		FTS_ERROR("get rx_num fail");
		ts_data->rx_num = RX_NUM_MAX;
	} else {
		if (rbuf <= RX_NUM_MAX && rbuf > 0)
			ts_data->rx_num = rbuf;
		else
			ts_data->rx_num = RX_NUM_MAX;
	}

	ts_data->pdata->ic_info.num_x = ts_data->tx_num;
	ts_data->pdata->ic_info.num_y = ts_data->rx_num;

	ts_data->pFrame_size = ts_data->tx_num * ts_data->rx_num * sizeof(int);
	ts_data->pFrame = devm_kzalloc(ts_data->dev, ts_data->pFrame_size, GFP_KERNEL);
	if (!ts_data->pFrame) {
		FTS_ERROR("failed to alloc pFrame buff");
		return -ENOMEM;
	}

	FTS_INFO("tx_num:%d, rx_num:%d, pFrame_size:%d", ts_data->tx_num, ts_data->rx_num, ts_data->pFrame_size);
	return 0;
}

static struct sec_input_sysfs_attr sysfs_list[] = {
	{SEC_INPUT_SYSFS("hw_param", TSP_SYSFS_HW_PARAM, fts_hw_param_show, NULL),},
	{SEC_INPUT_SYSFS("get_lp_dump", TSP_SYSFS_GET_LP_DUMP, fts_get_lp_dump_show, NULL),},
	{SEC_INPUT_SYSFS("sensitivity_mode", TSP_SYSFS_SENSITIVITY, fts_sensitivity_mode_show, fts_sensitivity_mode_store),},
	{SEC_INPUT_SYSFS("fod_pos", TSP_SYSFS_FOD_POS, fts_fod_pos_show, NULL),},
	{SEC_INPUT_SYSFS("fod_info", TSP_SYSFS_FOD_INFO, NULL, NULL),},
	{SEC_INPUT_SYSFS("virtual_prox", TSP_SYSFS_VIRTUAL_PROX, fts_virtual_prox_show, fts_virtual_prox_store),},
};

int fts_sec_cmd_init(struct fts_ts_data *ts_data)
{
	int retval = 0;

	FTS_FUNC_ENTER();

	retval = fts_sec_factory_test_init(ts_data);
	if (retval < 0) {
		FTS_ERROR("Failed to init sec_factory_test");
		return retval;
	}

	retval = sec_input_interface_open(ts_data->dev, SEC_CLASS_DEVT_TSP,
								sec_cmds, ARRAY_SIZE(sec_cmds), sysfs_list, ARRAY_SIZE(sysfs_list),
                                fts_get_attr_group());
	if (retval < 0) {
		FTS_ERROR("Failed to sec_cmd_init");
		return retval;
	}

	FTS_FUNC_EXIT();
	return 0;
}

void fts_sec_cmd_exit(struct fts_ts_data *ts_data)
{
	FTS_FUNC_ENTER();

    sec_input_interface_close(ts_data->dev, SEC_CLASS_DEVT_TSP);
}

MODULE_LICENSE("GPL");

