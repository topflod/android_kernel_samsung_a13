// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2014 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "sec_input_common.h"
#include "sec_input_cmd.h"
#include "sec_ts.h"

const char *str_power_state[3] = { "OFF", "LP", "ON" };
const char *str_use_case[CHECK_ALL + 1] = {
	"NONE",		// 0
	"OFF",		// 1	CHECK_POWEROFF
	"LP",		// 2	CHECK_LPMODE
	"LP/OFF",	// 3	CHECK_POWEROFF | CHECK_LPMODE
	"ON",		// 4	CHECK_POWERON
	"ON/OFF",	// 5	CHECK_POWEROFF | CHECK_POWERON
	"ON/LP",	// 6	CHECK_ON_LP
	"ON/LP/OFF",	// 7	CHECK_ALL
};

static void set_cmd_is_running(struct sec_cmd_data *data, int is_running)
{
	mutex_lock(&data->cmd_lock);
	atomic_set(&data->cmd_is_running, is_running);
	mutex_unlock(&data->cmd_lock);
}

bool sec_cmd_is_running(struct sec_cmd_data *data)
{
	return atomic_read(&data->cmd_is_running);
}
EXPORT_SYMBOL(sec_cmd_is_running);

void sec_cmd_set_cmd_exit(struct sec_cmd_data *data)
{
	set_cmd_is_running(data, 0);
}
EXPORT_SYMBOL(sec_cmd_set_cmd_exit);

void sec_cmd_set_default_result(struct sec_cmd_data *data)
{
	char *delim = ":";

	memset(data->cmd_result, 0x00, SEC_CMD_RESULT_STR_LEN_EXPAND);
	memcpy(data->cmd_result, data->cmd, SEC_CMD_STR_LEN);
	strlcat(data->cmd_result, delim, SEC_CMD_RESULT_STR_LEN_EXPAND);
	data->cmd_result_expand = 0;
	data->cmd_result_expand_count = 0;
}
EXPORT_SYMBOL(sec_cmd_set_default_result);

void sec_cmd_set_cmd_result_all(struct sec_cmd_data *data, char *buff, char *item)
{
	char *delim1 = " ";
	char *delim2 = ":";
	size_t cmd_result_len;

	if (!buff || !item) {
		input_err(true, sec_device_of_cmd(data), "%s: result buff or item name is null\n", __func__);
		return;
	}

	if (strnlen(item, SEC_CMD_RESULT_STR_LEN) == 0) {
		input_err(true, sec_device_of_cmd(data), "%s: item name is empty\n", __func__);
		return;
	}

	cmd_result_len = strnlen(data->cmd_result_all, SEC_CMD_RESULT_STR_LEN)
			+ strlen(delim1) + strnlen(item, SEC_CMD_RESULT_STR_LEN) + strlen(delim2)
			+ strnlen(buff, SEC_CMD_RESULT_STR_LEN);

	if (cmd_result_len >= SEC_CMD_RESULT_STR_LEN) {
		input_err(true, sec_device_of_cmd(data), "%s: cmd length is over %d (%zu)!!",
				__func__, SEC_CMD_RESULT_STR_LEN, cmd_result_len);
		return;
	}

	data->item_count++;
	strlcat(data->cmd_result_all, delim1, sizeof(data->cmd_result_all));
	strlcat(data->cmd_result_all, item, sizeof(data->cmd_result_all));
	strlcat(data->cmd_result_all, delim2, sizeof(data->cmd_result_all));
	strlcat(data->cmd_result_all, buff, sizeof(data->cmd_result_all));
}
EXPORT_SYMBOL(sec_cmd_set_cmd_result_all);

void sec_cmd_set_cmd_result(struct sec_cmd_data *data, char *buff)
{
	size_t cmd_result_len;

	if (!buff) {
		input_err(true, sec_device_of_cmd(data), "%s: result buff is null\n", __func__);
		strlcat(data->cmd_result, "NG", SEC_CMD_RESULT_STR_LEN_EXPAND);
		return;
	}

	cmd_result_len = strnlen(data->cmd_result, SEC_CMD_RESULT_STR_LEN_EXPAND)
			+ strnlen(buff, SEC_CMD_RESULT_STR_LEN_EXPAND);
	if (cmd_result_len >= SEC_CMD_RESULT_STR_LEN_EXPAND) {
		input_err(true, sec_device_of_cmd(data), "%s: cmd length is over %d (%zu)!!",
				__func__, SEC_CMD_RESULT_STR_LEN_EXPAND, cmd_result_len);
		strlcat(data->cmd_result, "NG", SEC_CMD_RESULT_STR_LEN_EXPAND);
		return;
	}

	data->cmd_result_expand = cmd_result_len / SEC_CMD_RESULT_STR_LEN;
	data->cmd_result_expand_count = 0;

	strlcat(data->cmd_result, buff, SEC_CMD_RESULT_STR_LEN_EXPAND);
}
EXPORT_SYMBOL(sec_cmd_set_cmd_result);

static bool sec_cmd_is_mode(int mode)
{
	return mode > SEC_COMMON_NONE && mode < SEC_COMMON_MAX;
}

static void sec_cmd_check_store_condition(struct sec_cmd_data *data, struct sec_cmd *sec_cmd_ptr)
{
	struct sec_ts_plat_data *plat_data = platform_of_cmd(data);
	int prev_result_len = 0;

	if (plat_data == NULL) {
		input_err(true, data->vendor_dev, "%s: need plat_data\n", __func__);
		sec_cmd_set_default_result(data);
		prev_result_len = (int)strlen(data->cmd_result);
		if (sec_cmd_ptr->cmd_func)
			sec_cmd_ptr->cmd_func(data);
		goto out;
	}

	sec_cmd_set_default_result(data);
	prev_result_len = (int)strlen(data->cmd_result);

	if (sec_input_cmp_ic_status(plat_data, sec_cmd_ptr->cmd_use_cases)) {
		if (sec_cmd_is_mode(sec_cmd_ptr->common_index)) {
			if (sec_cmd_ptr->common_index == SEC_COMMON_NOT_SUPPORT) {
				data->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
			} else if (sec_cmd_common_op[sec_cmd_ptr->common_index].enable) {
				if (sec_cmd_common_op[sec_cmd_ptr->common_index].cmd != sec_cmd_ptr->common_index) {
					input_err(true, plat_data->sec_dev, "%s:[%d, %d] index is not matched\n", __func__,
						sec_cmd_common_op[sec_cmd_ptr->common_index].cmd, sec_cmd_ptr->common_index);
					goto CMD_NG;
				}
				sec_cmd_common_op[sec_cmd_ptr->common_index].enable(data, sec_cmd_ptr);
			}
		} else if (sec_cmd_ptr->cmd_func) {
			sec_cmd_ptr->cmd_func(data);
		} else {
			goto CMD_NG;
		}
	} else {
		input_info(true, plat_data->sec_dev, "current_power:%s, not %s%s\n",
			str_power_state[atomic_read(&plat_data->power_state)],
			str_use_case[sec_cmd_ptr->cmd_use_cases],
			SEC_COMMON_NONE != sec_cmd_ptr->common_index ? ", call common func_forced" :
			sec_cmd_ptr->cmd_func_forced ? ", call force_func" : "");
		if (sec_cmd_ptr->common_index == SEC_COMMON_NOT_SUPPORT) {
			data->cmd_state = SEC_CMD_STATUS_NOT_APPLICABLE;
		} else if (sec_cmd_is_mode(sec_cmd_ptr->common_index)) {
			if (sec_cmd_common_op[sec_cmd_ptr->common_index].cmd != sec_cmd_ptr->common_index) {
				input_err(true, plat_data->sec_dev, "%s:[%d, %d] index is not matched\n", __func__,
							sec_cmd_common_op[sec_cmd_ptr->common_index].cmd, sec_cmd_ptr->common_index);
				goto CMD_NG;
			}
			if (sec_cmd_common_op[sec_cmd_ptr->common_index].save_value)
				sec_cmd_common_op[sec_cmd_ptr->common_index].save_value(data);
		} else if (sec_cmd_ptr->cmd_func_forced) {
			sec_cmd_ptr->cmd_func_forced(data);
		} else {
			goto CMD_NG;
		}
	}

out:
	if (prev_result_len == (int)strlen(data->cmd_result)) {
		if ((data->cmd_state == SEC_CMD_STATUS_WAITING) || (data->cmd_state == SEC_CMD_STATUS_OK))
			sec_cmd_set_cmd_result(data, "OK");
		else if (data->cmd_state == SEC_CMD_STATUS_NOT_APPLICABLE)
			sec_cmd_set_cmd_result(data, "NA");
		else
			sec_cmd_set_cmd_result(data, "NG");
	}

	if (sec_cmd_ptr->wait_read_result == EXIT_RESULT) {
		data->cmd_state = SEC_CMD_STATUS_WAITING;
		sec_cmd_set_cmd_exit(data);
	}

	return;
CMD_NG:
	data->cmd_state = SEC_CMD_STATUS_FAIL;
	sec_cmd_set_cmd_result(data, "NG");

	if (sec_cmd_ptr->wait_read_result == EXIT_RESULT)
		sec_cmd_set_cmd_exit(data);
}


static ssize_t cmd_store(struct device *dev,
		struct device_attribute *devattr, const char *buf, size_t count)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	char *cur, *start, *end;
	char buff[SEC_CMD_STR_LEN] = { 0 };
	int len, i;
	struct sec_cmd *sec_cmd_ptr = NULL;
	char delim = ',';
	bool cmd_found = false;
	int param_cnt = 0;

	if (!data) {
		input_err(true, dev, "%s: No platform data found\n", __func__);
		return -EINVAL;
	}

	if (strnlen(buf, SEC_CMD_STR_LEN) >= SEC_CMD_STR_LEN) {
		input_err(true, dev, "%s: cmd length(strlen(buf)) is over (%d,%s)!!\n",
				__func__, (int)strlen(buf), buf);
		return -EINVAL;
	}

	if (count >= (unsigned int)SEC_CMD_STR_LEN) {
		input_err(true, dev, "%s: cmd length(count) is over (%d,%s)!!\n",
				__func__, (unsigned int)count, buf);
		return -EINVAL;
	}

	if (atomic_read(&data->cmd_is_running)) {
		input_err(true, dev, "%s: other cmd is running.\n", __func__);
		return -EBUSY;
	}


	set_cmd_is_running(data, 1);

	data->cmd_state = SEC_CMD_STATUS_RUNNING;
	for (i = 0; i < ARRAY_SIZE(data->cmd_param); i++)
		data->cmd_param[i] = 0;

	len = (int)count;
	if (*(buf + len - 1) == '\n')
		len--;

	memset(data->cmd, 0x00, ARRAY_SIZE(data->cmd));
	memcpy(data->cmd, buf, len);

	cur = strchr(buf, (int)delim);
	if (cur)
		memcpy(buff, buf, cur - buf);
	else
		memcpy(buff, buf, len);

	input_dbg(false, dev, "%s: COMMAND = %s\n", __func__, buff);

	/* find command */
	list_for_each_entry(sec_cmd_ptr, &data->cmd_list_head, list) {
		if (!strncmp(buff, sec_cmd_ptr->cmd_name, SEC_CMD_STR_LEN)) {
			if (!sec_cmd_ptr->not_support_cmds) {
				cmd_found = true;
				if (sec_cmd_ptr->cmd_log) {
					char task_info[40];
					char tbuf[32];
					unsigned long long t;
					unsigned long nanosec_rem;

					memset(tbuf, 0x00, sizeof(tbuf));
					t = local_clock();
					nanosec_rem = do_div(t, 1000000000);
					snprintf(tbuf, sizeof(tbuf), "[q:%lu.%06lu]",
							(unsigned long)t,
							nanosec_rem / 1000);

					snprintf(task_info, 40, "\n[%d:%s:%s]", current->pid, current->comm, dev_name(dev));
#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
					sec_input_debug_command_history(task_info);
					sec_input_debug_command_history(data->cmd);
					sec_input_debug_command_history(tbuf);
#endif
				}
				break;
			}
			input_err(true, dev, "%s: [%s] is in not_support_cmds list\n", __func__, buff);
		}
	}

check_not_support_cmd:
	/* set not_support_cmd */
	if (!cmd_found) {
		list_for_each_entry(sec_cmd_ptr, &data->cmd_list_head, list) {
			if (!strncmp("not_support_cmd", sec_cmd_ptr->cmd_name,
				SEC_CMD_STR_LEN))
				break;
		}
	}

	/* parsing parameters */
	if (cur && cmd_found) {
		cur++;
		start = cur;
		memset(buff, 0x00, ARRAY_SIZE(buff));

		do {
			if (*cur == delim || cur - buf == len) {
				end = cur;
				memcpy(buff, start, end - start);
				*(buff + strnlen(buff, ARRAY_SIZE(buff))) = '\0';
				if (kstrtoint(buff, 10, data->cmd_param + param_cnt) < 0) {
					input_err(true, dev, "%s: error to parse parameter\n", __func__);
					cmd_found = false;
					goto check_not_support_cmd;
				}
				start = cur + 1;
				memset(buff, 0x00, ARRAY_SIZE(buff));
				param_cnt++;
			}
			cur++;
		} while ((cur - buf <= len) && (param_cnt < SEC_CMD_PARAM_NUM));
	}

	if (cmd_found) {
		char dbuff[13];
		char tdbuff[13 * SEC_CMD_PARAM_NUM] = { 0 };

		for (i = 0; i < param_cnt; i++) {
			snprintf(dbuff, sizeof(dbuff), "%d ", data->cmd_param[i]);
			strlcat(tdbuff, dbuff, sizeof(tdbuff));
		}

		if (param_cnt == 0)
			snprintf(tdbuff, sizeof(tdbuff), "none");

		input_info(true, dev, "%s: cmd = %s param = %s%s\n", __func__, sec_cmd_ptr->cmd_name,
			tdbuff, sec_cmd_ptr->wait_read_result ? " (wait)" : "");
	} else {
		input_info(false, dev, "%s: cmd = %s(%s)\n", __func__, buff, sec_cmd_ptr->cmd_name);
	}

	sec_cmd_check_store_condition(data, sec_cmd_ptr);

	if (cmd_found && sec_cmd_ptr->cmd_log) {
		char tbuf[32];
		unsigned long long t;
		unsigned long nanosec_rem;

		memset(tbuf, 0x00, sizeof(tbuf));
		t = local_clock();
		nanosec_rem = do_div(t, 1000000000);
		snprintf(tbuf, sizeof(tbuf), "[r:%lu.%06lu]",
				(unsigned long)t,
				nanosec_rem / 1000);
#if IS_ENABLED(CONFIG_SEC_DEBUG_TSP_LOG)
		sec_input_debug_command_history(tbuf);
#endif
	}

	return count;
}


static ssize_t cmd_status_show(struct device *dev,
				 struct device_attribute *devattr, char *buf)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	char buff[16] = { 0 };

	if (!data) {
		input_err(true, dev, "%s: No platform data found\n", __func__);
		return -EINVAL;
	}

	if (data->cmd_state == SEC_CMD_STATUS_WAITING)
		snprintf(buff, sizeof(buff), "WAITING");

	else if (data->cmd_state == SEC_CMD_STATUS_RUNNING)
		snprintf(buff, sizeof(buff), "RUNNING");

	else if (data->cmd_state == SEC_CMD_STATUS_OK)
		snprintf(buff, sizeof(buff), "OK");

	else if (data->cmd_state == SEC_CMD_STATUS_FAIL)
		snprintf(buff, sizeof(buff), "FAIL");

	else if (data->cmd_state == SEC_CMD_STATUS_EXPAND)
		snprintf(buff, sizeof(buff), "EXPAND");

	else if (data->cmd_state == SEC_CMD_STATUS_NOT_APPLICABLE)
		snprintf(buff, sizeof(buff), "NOT_APPLICABLE");

	input_dbg(false, dev, "%s: %d, %s\n", __func__, data->cmd_state, buff);

	return snprintf(buf, sizeof(buff), "%s\n", buff);
}

static ssize_t cmd_status_all_show(struct device *dev,
				 struct device_attribute *devattr, char *buf)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	char buff[16] = { 0 };

	if (!data) {
		input_err(true, dev, "%s: No platform data found\n", __func__);
		return -EINVAL;
	}

	if (data->cmd_all_factory_state == SEC_CMD_STATUS_WAITING)
		snprintf(buff, sizeof(buff), "WAITING");

	else if (data->cmd_all_factory_state == SEC_CMD_STATUS_RUNNING)
		snprintf(buff, sizeof(buff), "RUNNING");

	else if (data->cmd_all_factory_state == SEC_CMD_STATUS_OK)
		snprintf(buff, sizeof(buff), "OK");

	else if (data->cmd_all_factory_state == SEC_CMD_STATUS_FAIL)
		snprintf(buff, sizeof(buff), "FAIL");

	else if (data->cmd_state == SEC_CMD_STATUS_EXPAND)
		snprintf(buff, sizeof(buff), "EXPAND");

	else if (data->cmd_all_factory_state == SEC_CMD_STATUS_NOT_APPLICABLE)
		snprintf(buff, sizeof(buff), "NOT_APPLICABLE");

	input_dbg(false, dev, "%s: %d, %s\n", __func__, data->cmd_all_factory_state, buff);

	return snprintf(buf, sizeof(buff), "%s\n", buff);
}

static ssize_t cmd_result_show(struct device *dev,
				 struct device_attribute *devattr, char *buf)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	int size;

	if (!data) {
		input_err(true, dev, "%s: No platform data found\n", __func__);
		return -EINVAL;
	}

	size = snprintf(buf, SEC_CMD_RESULT_STR_LEN, "%s\n",
		data->cmd_result + (SEC_CMD_RESULT_STR_LEN - 1) * data->cmd_result_expand_count);

	if (data->cmd_result_expand_count != data->cmd_result_expand) {
		data->cmd_state = SEC_CMD_STATUS_EXPAND;
		data->cmd_result_expand_count++;
	} else {
		data->cmd_state = SEC_CMD_STATUS_WAITING;
	}

	input_info(false, dev, "%s: %s", __func__, buf);

	sec_cmd_set_cmd_exit(data);

	return size;
}

static ssize_t cmd_result_all_show(struct device *dev,
				 struct device_attribute *devattr, char *buf)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	int size;

	if (!data) {
		input_err(true, dev, "%s: No platform data found\n", __func__);
		return -EINVAL;
	}

	data->cmd_state = SEC_CMD_STATUS_WAITING;
	input_info(false, dev, "%s: %d, %s\n", __func__, data->item_count, data->cmd_result_all);
	size = snprintf(buf, SEC_CMD_RESULT_STR_LEN, "%d%s\n", data->item_count, data->cmd_result_all);

	sec_cmd_set_cmd_exit(data);

	data->item_count = 0;
	memset(data->cmd_result_all, 0x00, SEC_CMD_RESULT_STR_LEN);

	return size;
}

static ssize_t cmd_list_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct sec_cmd_data *data = cmd_of_sec_device(dev);
	struct sec_cmd *sec_cmd_ptr = NULL;
	char *buffer;
	char buffer_name[SEC_CMD_STR_LEN];
	int ret = 0;

	buffer = kzalloc(data->cmd_buffer_size + 30, GFP_KERNEL);
	if (!buffer)
		return -ENOMEM;

	snprintf(buffer, 30, "++factory command list++\n");

	list_for_each_entry(sec_cmd_ptr, &data->cmd_list_head, list) {
		if (sec_cmd_ptr->not_support_cmds)
			continue;
		if (strncmp(sec_cmd_ptr->cmd_name, "not_support_cmd", 15)) {
			snprintf(buffer_name, SEC_CMD_STR_LEN, "%s\n", sec_cmd_ptr->cmd_name);
			strlcat(buffer, buffer_name, data->cmd_buffer_size + 30);
		}
	}

	ret = snprintf(buf, SEC_CMD_BUF_SIZE, "%s\n", buffer);
	kfree(buffer);

	return ret;
}

static DEVICE_ATTR(cmd, 0220, NULL, cmd_store);
static DEVICE_ATTR_RO(cmd_status);
static DEVICE_ATTR_RO(cmd_status_all);
static DEVICE_ATTR_RO(cmd_result);
static DEVICE_ATTR_RO(cmd_result_all);
static DEVICE_ATTR_RO(cmd_list);

static struct attribute *sec_cmd_attrs[] = {
	&dev_attr_cmd.attr,
	&dev_attr_cmd_status.attr,
	&dev_attr_cmd_status_all.attr,
	&dev_attr_cmd_result.attr,
	&dev_attr_cmd_result_all.attr,
	&dev_attr_cmd_list.attr,
	NULL,
};

static struct attribute_group sec_cmd_attr_group = {
	.attrs = sec_cmd_attrs,
};

static void sec_cmd_parse_dt_not_support_cmds(struct sec_ts_plat_data *pdata, struct sec_cmd_data *data)
{
	struct device *dev;
	struct device_node *np;
	struct sec_cmd *sec_cmd_ptr = NULL;
	int count = 0;
	int ii = 0;
	int ret = 0;

	SEC_NULL_RETURN(data);
	SEC_NULL_RETURN(pdata);
	SEC_NULL_RETURN(pdata->dev);
	SEC_NULL_RETURN(pdata->dev->of_node);
	dev = pdata->dev;
	np = dev->of_node;

	count = of_property_count_strings(np, "sec_cmd,not_support_cmds");
	for (ii = 0; ii < count; ii++) {
		const char *buff;

		ret = of_property_read_string_index(np, "sec_cmd,not_support_cmds", ii, &buff);
		if (ret < 0 || strlen(buff) <= 0) {
			input_err(true, dev, "%s: failed get sec_cmd,not_support_cmds: %d, %lu\n", __func__, ret, strlen(buff));
			return;
		}
		list_for_each_entry(sec_cmd_ptr, &data->cmd_list_head, list) {
			if (!strncmp(buff, sec_cmd_ptr->cmd_name, SEC_CMD_STR_LEN))
				sec_cmd_ptr->not_support_cmds = true;
		}

		input_info(true, dev, "%s: sec_cmd,not_support_cmds(%d): %s\n", __func__, ii, buff);
	}
}

int sec_cmd_init(struct device *sec_dev, struct sec_cmd_data *data, struct sec_cmd *cmds,
			int len, const char *device_name)
{
	int i, ret;
	struct sec_ts_plat_data *pdata;

	SEC_NULL_RETURN_ERR(sec_dev);
	SEC_NULL_RETURN_ERR(data);
	SEC_NULL_RETURN_ERR(cmds);
	SEC_NULL_RETURN_ERR(device_name);
	pdata = dev_get_drvdata(sec_dev);

	SEC_NULL_RETURN_ERR(pdata);

	INIT_LIST_HEAD(&data->cmd_list_head);

	data->vendor_dev = pdata->dev;
	data->cmd_buffer_size = 0;
	for (i = 0; i < len; i++) {
		list_add_tail(&cmds[i].list, &data->cmd_list_head);
		if (cmds[i].cmd_name) {
			data->cmd_buffer_size += strlen(cmds[i].cmd_name) + 1;
			if (cmds[i].common_index == SEC_COMMON_FW_VER_BIN)
				data->get_fw_ver_bin = cmds[i].common_vendor_func;
			else if (cmds[i].common_index == SEC_COMMON_FW_VER_IC)
				data->get_fw_ver_ic = cmds[i].common_vendor_func;
		}
	}

	mutex_init(&data->cmd_lock);
	mutex_init(&data->fs_lock);

	set_cmd_is_running(data, 0);

	data->cmd_result = kzalloc(SEC_CMD_RESULT_STR_LEN_EXPAND, GFP_KERNEL);
	if (!data->cmd_result)
		goto err_alloc_cmd_result;

	sec_cmd_parse_dt_not_support_cmds(pdata, data);

	ret = sysfs_create_group(&sec_dev->kobj, &sec_cmd_attr_group);
	if (ret < 0) {
		input_err(true, sec_dev, "%s: failed(%d) to create sysfs group\n", __func__, ret);
		goto err_sysfs_group;
	}
	input_info(true, sec_dev, "%s: cmd init done\n", __func__);
	return 0;

err_sysfs_group:

	kfree(data->cmd_result);

err_alloc_cmd_result:
	mutex_destroy(&data->cmd_lock);
	list_del(&data->cmd_list_head);
	input_fail_hist(true, sec_dev, "%s: failed\n", __func__);

	return -ENODEV;
}

void sec_cmd_exit(struct device *sec_dev, struct sec_cmd_data *data)
{

	SEC_NULL_RETURN(sec_dev);
	SEC_NULL_RETURN(data);

	input_info(true, sec_dev, "%s\n", __func__);

	kfree(data->cmd_result);
	mutex_destroy(&data->cmd_lock);
	list_del(&data->cmd_list_head);
}

void sec_cmd_get_avt_info(void *device_data)
{
	struct sec_cmd_data *sec = (struct sec_cmd_data *)device_data;
	struct sec_ts_plat_data *plat_data = platform_of_cmd(sec);
	char buff[SEC_CMD_STR_LEN];

	sec->cmd_state = SEC_CMD_STATUS_FAIL;
	SEC_NULL_RETURN(plat_data);

	sec_cmd_set_default_result(sec);
	snprintf(buff, sizeof(buff), "bringup:%d,probe_time:%lld,enable_time:%lld,update_check:%d,probe_work:%d",
			plat_data->bringup, plat_data->probe_time, plat_data->enable_time,
			plat_data->use_common_update_check, plat_data->probe_work_called);

	sec->cmd_state = SEC_CMD_STATUS_OK;
	sec_cmd_set_cmd_result(sec, buff);

	input_info(true, plat_data->dev, "%s: %s\n", __func__, buff);
}
EXPORT_SYMBOL(sec_cmd_get_avt_info);

MODULE_DESCRIPTION("Samsung input command");
MODULE_LICENSE("GPL");
