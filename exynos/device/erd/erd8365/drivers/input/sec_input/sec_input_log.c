// SPDX-License-Identifier: GPL-2.0
/*
 * sec_input_log.c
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

#include "sec_ts.h"
#include "sec_input_log.h"
#include "sec_input_common.h"

static int log_index;
static int log_index_fix;
static int log_index_full;
static char *log_buf;
static unsigned int log_size;

static int fail_hist_index;
static int fail_hist_index_fix;
static int fail_hist_index_full;
static char *fail_hist_buf;
static unsigned int fail_hist_size;

static int raw_data_index_main;
static int raw_data_index_sub;
static int raw_data_index;
static int raw_data_index_full;
static char *raw_data_buf;
static unsigned int raw_data_size;

static int command_history_index;
static int command_history_index_full;
static char *command_history_buf;
static unsigned int command_history_size;

/* Sponge Infinite dump */
static int sponge_log_index;
static int sponge_log_index_full;
static char *sponge_log_buf;
static unsigned int sponge_log_size;

static struct mutex log_mutex;

static size_t log_timestamp(unsigned long idx, char *tbuf)
{
	/* Add the current time stamp */
	unsigned long long t;
	unsigned long nanosec_rem;

	t = local_clock();
	nanosec_rem = do_div(t, 1000000000);

	snprintf(tbuf, SEC_INPUT_LOG_TIMESTAMP_SIZE, "[%5lu.%06lu] ", (unsigned long)t, nanosec_rem / 1000);

	return strlen(tbuf);
}

void sec_input_sponge_log(char *buf)
{
	int len = 0;
	char tbuf[SEC_INPUT_LOG_TIMESTAMP_SIZE];
	unsigned int idx;
	size_t size, total_size, time_size;

	/* In case of sec_input_log_setup is failed */
	if (!sponge_log_size || !sponge_log_buf)
		return;

	mutex_lock(&log_mutex);
	idx = sponge_log_index;
	size = strlen(buf);
	time_size = log_timestamp(idx, tbuf);
	total_size = size + time_size + SEC_INPUT_LOG_EXTRA_SIZE;

	/* Overflow buffer size */
	if (idx + total_size >= sponge_log_size) {
		len = scnprintf(&sponge_log_buf[0], total_size, "%s%s", tbuf, buf);
		sponge_log_index_full = sponge_log_index;
		sponge_log_index = len;
	} else {
		len = scnprintf(&sponge_log_buf[idx], total_size, "%s%s", tbuf, buf);
		sponge_log_index += len;
		sponge_log_index_full = max(sponge_log_index, sponge_log_index_full);
	}
	mutex_unlock(&log_mutex);
}
EXPORT_SYMBOL(sec_input_sponge_log);

static ssize_t sponge_log_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;

	if (!sponge_log_buf)
		return 0;

	mutex_lock(&log_mutex);
	if (pos >= sponge_log_index_full) {
		mutex_unlock(&log_mutex);
		return 0;
	}

	count = min_t(size_t, len, sponge_log_index_full - pos);
	if (copy_to_user(buf, sponge_log_buf + pos, count)) {
		mutex_unlock(&log_mutex);
		return -EFAULT;
	}

	mutex_unlock(&log_mutex);
	*offset += count;
	return count;
}

void sec_input_debug_log_msg(char *msg, char *buf)
{
	char tbuf[SEC_INPUT_LOG_TIMESTAMP_SIZE];
	int len = 0;
	unsigned int idx;
	size_t size, size_dev_name, time_size, total_size;

	/* In case of sec_input_log_setup is failed */
	if (!log_size || !log_buf)
		return;

	mutex_lock(&log_mutex);

	idx = log_index;
	size = strlen(buf);
	size_dev_name = strlen(msg);
	time_size = log_timestamp(idx, tbuf);
	total_size = size + size_dev_name + time_size + SEC_INPUT_LOG_EXTRA_SIZE;

	/* Overflow buffer size */
	if (idx + total_size >= log_size) {
		if (log_index_fix + total_size >= log_size) {
			mutex_unlock(&log_mutex);
			return;
		}
		len = scnprintf(&log_buf[log_index_fix], total_size, "%s%s : %s", tbuf, msg, buf);
		log_index_full = log_index;
		log_index = log_index_fix + len;
	} else {
		len = scnprintf(&log_buf[idx], total_size, "%s%s : %s", tbuf, msg, buf);
		log_index += len;
		log_index_full = max(log_index_full, log_index);
	}
	mutex_unlock(&log_mutex);
}

void sec_input_debug_fail_hist(char *msg, char *buf)
{
	char tbuf[SEC_INPUT_LOG_TIMESTAMP_SIZE];
	int len = 0;
	unsigned int idx;
	size_t size, size_dev_name, time_size, total_size;

	/* In case of sec_input_log_setup is failed */
	if (!fail_hist_size || !fail_hist_buf)
		return;

	mutex_lock(&log_mutex);

	idx = fail_hist_index;
	size = strlen(buf);
	size_dev_name = strlen(msg);
	time_size = log_timestamp(idx, tbuf);
	total_size = size + size_dev_name + time_size + SEC_INPUT_LOG_EXTRA_SIZE;

	/* Overflow buffer size */
	if (idx + total_size >= fail_hist_size) {
		if (fail_hist_index_fix + total_size >= fail_hist_size) {
			mutex_unlock(&log_mutex);
			return;
		}
		len = scnprintf(&fail_hist_buf[fail_hist_index_fix], total_size, "%s%s : %s", tbuf, msg, buf);
		fail_hist_index_full = fail_hist_index;
		fail_hist_index = fail_hist_index_fix + len;
	} else {
		len = scnprintf(&fail_hist_buf[idx], total_size, "%s%s : %s", tbuf, msg, buf);
		fail_hist_index += len;
		fail_hist_index_full = max(fail_hist_index_full, fail_hist_index);
	}
	mutex_unlock(&log_mutex);
}

void sec_input_debug_raw_data_msg(int mode, char *msg, char *buf)
{
	char tbuf[SEC_INPUT_LOG_TIMESTAMP_SIZE];
	int len = 0;
	unsigned int idx;
	size_t size, size_dev_name, time_size, total_size;

	/* In case of sec_input_log_setup is failed */
	if (!raw_data_size || !raw_data_buf)
		return;

	mutex_lock(&log_mutex);

	if (mode == FOLD_ID_MAIN)
		idx = raw_data_index_main;
	else if (mode == FOLD_ID_SUB)
		idx = raw_data_index_sub;
	else
		idx = raw_data_index;

	size = strlen(buf);
	size_dev_name = strlen(msg);
	time_size = log_timestamp(idx, tbuf);
	total_size = size + size_dev_name + time_size + SEC_INPUT_LOG_EXTRA_SIZE;

	if (mode == FOLD_ID_MAIN) {
		/* Overflow buffer size */
		if (idx + total_size >= (raw_data_size / 2)) {
			len = scnprintf(&raw_data_buf[0], total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index_main = len;
		} else {
			len = scnprintf(&raw_data_buf[idx], total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index_main += len;
		}
	} else if (mode == FOLD_ID_SUB) {
		/* Overflow buffer size */
		if (idx + total_size >= raw_data_size) {
			len = scnprintf(&raw_data_buf[raw_data_size / 2],
					total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index_sub = raw_data_size / 2 + len;
		} else {
			len = scnprintf(&raw_data_buf[idx], total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index_sub += len;
		}
	} else {
		/* Overflow buffer size */
		if (idx + total_size >= raw_data_size) {
			len = scnprintf(&raw_data_buf[0], total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index_full = raw_data_index;
			raw_data_index = len;
		} else {
			len = scnprintf(&raw_data_buf[idx], total_size, "%s%s : %s", tbuf, msg, buf);
			raw_data_index += len;
			raw_data_index_full = max(raw_data_index, raw_data_index_full);
		}
	}
	mutex_unlock(&log_mutex);
}

void sec_input_debug_command_history(char *buf)
{
	int len = 0;
	unsigned int idx;
	size_t size, total_size;

	/* In case of sec_input_log_setup is failed */
	if (!command_history_size || !command_history_buf)
		return;

	mutex_lock(&log_mutex);
	idx = command_history_index;
	size = strlen(buf);
	total_size = size + SEC_INPUT_LOG_EXTRA_SIZE;

	/* Overflow buffer size */
	if (idx + total_size >= command_history_size) {
		len = scnprintf(&command_history_buf[0], total_size, "%s", buf);
		command_history_index_full = command_history_index;
		command_history_index = len;
	} else {
		len = scnprintf(&command_history_buf[idx], total_size, "%s", buf);
		command_history_index += len;
		command_history_index_full = max(command_history_index,
				command_history_index_full);
	}
	mutex_unlock(&log_mutex);
}

void sec_input_raw_data_clear(int mode)
{
	if (!raw_data_size || !raw_data_buf)
		return;

	mutex_lock(&log_mutex);
	if (mode == FOLD_ID_MAIN) {
		raw_data_index_main = 0;
		memset(raw_data_buf, 0x00, raw_data_size / 2);
	} else if (mode == FOLD_ID_SUB) {
		raw_data_index_sub = raw_data_size / 2;
		memset(raw_data_buf + raw_data_index_sub, 0x00, raw_data_size / 2);
	} else {
		raw_data_index = 0;
		raw_data_index_full = 0;
		memset(raw_data_buf, 0x00, raw_data_size);
	}
	mutex_unlock(&log_mutex);
}
EXPORT_SYMBOL(sec_input_raw_data_clear);

void sec_input_log_fix(void)
{
	char *buf = "FIX LOG!\n";
	char tbuf[SEC_INPUT_LOG_TIMESTAMP_SIZE];
	int len = 0;
	unsigned int idx;
	size_t size, time_size, total_size;

	/* In case of sec_input_log_setup is failed */
	if (!log_size || !log_buf)
		return;

	mutex_lock(&log_mutex);
	idx = log_index;
	size = strlen(buf);
	time_size = log_timestamp(idx, tbuf);
	total_size = size + time_size + SEC_INPUT_LOG_EXTRA_SIZE;

	/* Overflow buffer size */
	if (idx + total_size >= log_size) {
		if (log_index_fix + total_size >= log_size) {
			mutex_unlock(&log_mutex);
			return;
		}
		len = scnprintf(&log_buf[log_index_fix], total_size, "%s%s", tbuf, buf);
		log_index = log_index_fix + len;
	} else {
		len = scnprintf(&log_buf[idx], total_size, "%s%s", tbuf, buf);
		log_index += len;
	}
	log_index_fix = log_index;
	log_index_full = max(log_index_full, log_index);
	mutex_unlock(&log_mutex);
}
EXPORT_SYMBOL(sec_input_log_fix);

static ssize_t log_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;

	if (!log_buf)
		return 0;

	mutex_lock(&log_mutex);
	if (pos >= log_index_full) {
		mutex_unlock(&log_mutex);
		return 0;
	}

	count = min_t(size_t, len, log_index_full - pos);
	if (copy_to_user(buf, log_buf + pos, count)) {
		mutex_unlock(&log_mutex);
		return -EFAULT;
	}

	mutex_unlock(&log_mutex);
	*offset += count;
	return count;
}

static ssize_t fail_hist_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;

	if (!fail_hist_buf)
		return 0;

	mutex_lock(&log_mutex);
	if (pos >= fail_hist_index_full) {
		mutex_unlock(&log_mutex);
		return 0;
	}

	count = min_t(size_t, len, fail_hist_index_full - pos);
	if (copy_to_user(buf, fail_hist_buf + pos, count)) {
		mutex_unlock(&log_mutex);
		return -EFAULT;
	}

	mutex_unlock(&log_mutex);
	*offset += count;
	return count;
}

#if IS_ENABLED(CONFIG_SEC_INPUT_MULTI_DEVICE)
static ssize_t raw_data_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;
	int pos_range;

	if (!raw_data_buf)
		return 0;

	pos_range = raw_data_index_main + (raw_data_index_sub - (raw_data_size / 2));
	if (pos_range < 0)
		return 0;
	if (pos >= pos_range)
		return 0;

	if (pos < raw_data_index_main) {
		count = min_t(size_t, len, raw_data_index_main - pos);
		if (copy_to_user(buf, raw_data_buf + pos, count))
			return -EFAULT;
	} else {
		count = min_t(size_t, len, raw_data_index_sub - (raw_data_size / 2)
						- (pos - raw_data_index_main));
		if (copy_to_user(buf, &raw_data_buf[raw_data_size / 2] + (pos - raw_data_index_main), count))
			return -EFAULT;
	}

	*offset += count;
	return count;
}
#else
static ssize_t raw_data_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;

	if (!raw_data_buf)
		return 0;

	mutex_lock(&log_mutex);
	if (pos >= raw_data_index_full) {
		mutex_unlock(&log_mutex);
		return 0;
	}

	count = min_t(size_t, len, raw_data_index_full - pos);
	if (copy_to_user(buf, raw_data_buf + pos, count)) {
		mutex_unlock(&log_mutex);
		return -EFAULT;
	}
	mutex_unlock(&log_mutex);

	*offset += count;
	return count;
}
#endif

static ssize_t command_history_read(struct file *file, char __user *buf,
					size_t len, loff_t *offset)
{
	loff_t pos = *offset;
	ssize_t count;

	if (!command_history_buf)
		return 0;

	mutex_lock(&log_mutex);
	if (pos >= command_history_index_full) {
		mutex_unlock(&log_mutex);
		return 0;
	}

	count = min_t(size_t, len, command_history_index_full - pos);
	if (copy_to_user(buf, command_history_buf + pos, count)) {
		mutex_unlock(&log_mutex);
		return -EFAULT;
	}
	mutex_unlock(&log_mutex);

	*offset += count;
	return count;
}

static sec_input_proc_ops(THIS_MODULE, tsp_msg_file_ops, log_read, NULL);
static sec_input_proc_ops(THIS_MODULE, tsp_fail_hist_file_ops, fail_hist_read, NULL);
static sec_input_proc_ops(THIS_MODULE, tsp_raw_data_file_ops, raw_data_read, NULL);
static sec_input_proc_ops(THIS_MODULE, tsp_command_history_file_ops, command_history_read, NULL);
static sec_input_proc_ops(THIS_MODULE, tsp_sponge_log_file_ops, sponge_log_read, NULL);

int sec_input_log_init(void)
{
	struct proc_dir_entry *entry_tsp_msg, *entry_tsp_fail_hist,
			*entry_tsp_raw_data, *entry_tsp_cmd_hist, *entry_tsp_sponge_log;
	char *vaddr_log, *vaddr_fail_hist, *vaddr_raw_data,
			*vaddr_command_history, *vaddr_sponge_log;

	pr_info("%s %s: init start\n", SECLOG, __func__);

	mutex_init(&log_mutex);

	log_size = SEC_INPUT_LOG_BUF_SIZE;
	vaddr_log = kmalloc(log_size, GFP_KERNEL | __GFP_COMP);
	if (!vaddr_log)
		pr_info("%s %s: ERROR! vaddr_log alloc failed!\n", SECLOG, __func__);

	log_buf = vaddr_log;

	fail_hist_size = SEC_INPUT_FAIL_HIST_BUF_SIZE;
	vaddr_fail_hist = kmalloc(fail_hist_size, GFP_KERNEL | __GFP_COMP);
	if (!vaddr_fail_hist)
		pr_info("%s %s: ERROR! vaddr_fail_hist alloc failed!\n", SECLOG, __func__);

	fail_hist_buf = vaddr_fail_hist;

	raw_data_size = SEC_INPUT_RAW_DATA_BUF_SIZE;
	vaddr_raw_data = kmalloc(raw_data_size, GFP_KERNEL | __GFP_COMP);
	if (!vaddr_raw_data)
		pr_info("%s %s: ERROR! vaddr_raw_data alloc failed!\n", SECLOG, __func__);

	raw_data_buf = vaddr_raw_data;

	raw_data_index_sub = (raw_data_size / 2);

	command_history_size = SEC_INPUT_COMMAND_HISTORY_BUF_SIZE;
	vaddr_command_history = kmalloc(command_history_size, GFP_KERNEL | __GFP_COMP);
	if (!vaddr_command_history)
		pr_info("%s %s: ERROR! vaddr_command_history alloc failed!\n", SECLOG, __func__);

	command_history_buf = vaddr_command_history;

	sponge_log_size = SEC_INPUT_SPONGE_LOG_BUF_SIZE;
	vaddr_sponge_log = kmalloc(sponge_log_size, GFP_KERNEL | __GFP_COMP);
	if (!vaddr_sponge_log)
		pr_info("%s %s: ERROR! vaddr_sponge_log alloc failed!\n", SECLOG, __func__);

	sponge_log_buf = vaddr_sponge_log;

	if (log_buf) {
		entry_tsp_msg = proc_create("tsp_msg", S_IFREG | 0440,
				NULL, &tsp_msg_file_ops);
		if (!entry_tsp_msg)
			pr_err("%s %s: failed to create proc entry of tsp_msg\n", SECLOG, __func__);
	}

	if (fail_hist_buf) {
		entry_tsp_fail_hist = proc_create("tsp_fail_hist_all", S_IFREG | 0444,
				NULL, &tsp_fail_hist_file_ops);
		if (!entry_tsp_fail_hist)
			pr_err("%s %s: failed to create proc entry of tsp_fail_hist_all\n", SECLOG, __func__);
	}

	if (raw_data_buf) {
		entry_tsp_raw_data = proc_create("tsp_raw_data", S_IFREG | 0444,
				NULL, &tsp_raw_data_file_ops);
		if (!entry_tsp_raw_data)
			pr_err("%s %s: failed to create proc entry of tsp_raw_data\n", SECLOG, __func__);
	}

	if (command_history_buf) {
		entry_tsp_cmd_hist = proc_create("tsp_cmd_hist", S_IFREG | 0444,
				NULL, &tsp_command_history_file_ops);
		if (!entry_tsp_cmd_hist)
			pr_err("%s %s: failed to create proc entry of tsp_command_history\n", SECLOG, __func__);
	}

	if (sponge_log_buf) {
		entry_tsp_sponge_log = proc_create("tsp_sponge_log", S_IFREG | 0444,
				NULL, &tsp_sponge_log_file_ops);
		if (!entry_tsp_sponge_log)
			pr_err("%s %s: failed to create proc entry of tsp_sponge_log\n", SECLOG, __func__);
	}

	pr_info("%s %s: init done\n", SECLOG, __func__);

	return 0;
}

MODULE_DESCRIPTION("Samsung debug sysfs for Input module");
MODULE_LICENSE("GPL");
