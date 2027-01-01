// SPDX-License-Identifier: GPL-2.0-only
/*
 * Mailbox between the application processor and the APM power firmware.
 *
 * Copyright (c) 2015 Samsung Electronics Co., Ltd.
 *		http://www.samsung.com
 *
 * From the Galaxy A13's 5.10 kernel. Differences for 6.12:
 *  - The header structures in SRAM are copied out with memcpy_fromio(). SRAM
 *    is mapped as device memory, where the unaligned loads that the compiler
 *    and the newer string routines use would fault.
 *  - A firmware that stops answering makes the calls on that channel fail
 *    with -ETIMEDOUT instead of crashing the kernel. The channel stays shut
 *    afterwards: a late answer could be taken for that of a later command,
 *    because sequence numbers repeat after 63 messages.
 *  - The kernel does not copy the SRAM at a panic: 5.10 does not either when
 *    debug-snapshot is a module, as on the A13. The bootloader gets its address.
 */

#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/panic_notifier.h>
#include <linux/platform_device.h>
#include <linux/sched.h>
#include <linux/sched/clock.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <soc/samsung/debug-snapshot.h>

#include "acpm.h"
#include "acpm_ipc.h"
#include "fw_header/framework.h"

static struct acpm_ipc_info *acpm_ipc;
static struct workqueue_struct *update_log_wq;
static struct acpm_debug_info *acpm_debug;
static bool is_acpm_stop_log;
static bool acpm_stop_log_req;
struct acpm_framework *acpm_initdata;
void __iomem *acpm_srambase;
static u32 acpm_period = APM_PERITIMER_NS_PERIOD;

static bool is_rt_dl_task_policy(void)
{
	return current->policy == SCHED_FIFO || current->policy == SCHED_RR ||
		current->policy == SCHED_DEADLINE;
}

void acpm_ipc_set_waiting_mode(bool mode)
{
	if (acpm_ipc)
		acpm_ipc->w_mode = mode;
}

void acpm_fw_log_level(unsigned int on)
{
	if (acpm_debug)
		acpm_debug->debug_log_level = on;
}

static bool sram_range_ok(struct acpm_ipc_info *ipc, u32 offset, u32 size)
{
	return !(offset % 4) && size <= ipc->sram_size &&
		offset <= ipc->sram_size - size;
}

bool acpm_sram_range_ok(u32 offset, u32 size)
{
	return acpm_ipc && offset <= acpm_ipc->sram_size &&
		size <= acpm_ipc->sram_size - offset;
}

void timestamp_write(void)
{
	unsigned long long cur_clk;
	unsigned long long sys_tick;
	unsigned long flags;
	unsigned int tmp_index;

	if (!acpm_debug->num_timestamps || !exynos_acpm_timer_ready())
		return;

	spin_lock_irqsave(&acpm_debug->lock, flags);

	tmp_index = __raw_readl(acpm_debug->time_index);
	if (tmp_index >= acpm_debug->num_timestamps)
		tmp_index = 0;

	sys_tick = exynos_get_peri_timer_icvra();
	sys_tick = acpm_debug->timestamps[tmp_index] + sys_tick * acpm_period;
	cur_clk = sched_clock();

	tmp_index++;

	if (tmp_index == acpm_debug->num_timestamps)
		tmp_index = 0;

	acpm_debug->timestamps[tmp_index] = cur_clk;
	__raw_writeq(cur_clk, acpm_debug->fw_timestamps + tmp_index * sizeof(u64));

	__raw_writel(tmp_index, acpm_debug->time_index);
	exynos_acpm_timer_clear();

	if (sys_tick > cur_clk)
		acpm_period--;
	else
		acpm_period++;

	spin_unlock_irqrestore(&acpm_debug->lock, flags);
}

void acpm_log_print(void)
{
	unsigned int front;
	unsigned int rear;
	unsigned int id;
	unsigned int index;
	unsigned int count;
	unsigned char str[9] __aligned(4) = {0,};
	unsigned int val;
	unsigned int log_header;
	unsigned long long time;
	unsigned int log_level;
	unsigned long flags;
	void __iomem *entry;

	if (is_acpm_stop_log || !acpm_debug->log_buff_len)
		return;

	/* Whoever holds the lock is emptying the buffer already */
	if (!spin_trylock_irqsave(&acpm_debug->log_lock, flags))
		return;

	/* ACPM Log data dequeue & print */
	front = __raw_readl(acpm_debug->log_buff_front);
	rear = __raw_readl(acpm_debug->log_buff_rear);

	while (rear != front) {
		if (rear >= acpm_debug->log_buff_len ||
				front >= acpm_debug->log_buff_len) {
			pr_err_once("[ACPM] bad log pointers: rear %u front %u\n",
					rear, front);
			break;
		}
		entry = acpm_debug->log_buff_base + acpm_debug->log_buff_size * rear;
		log_header = __raw_readl(entry);

		/* log header information
		 * id: [31:28]
		 * log level : [19]
		 * index: [24:20]
		 * apm systick count: [15:0]
		 */
		id = (log_header & (0xF << LOG_ID_SHIFT)) >> LOG_ID_SHIFT;
		log_level = (log_header & (0x1 << LOG_LEVEL)) >> LOG_LEVEL;
		index = (log_header & (0x1f << LOG_TIME_INDEX)) >> LOG_TIME_INDEX;
		count = log_header & 0xffff;

		/* string length: log_buff_size - header(4) - integer_data(4) */
		__ioread32_copy(str, entry + 4, (acpm_debug->log_buff_size - 8) / 4);

		val = __raw_readl(entry + acpm_debug->log_buff_size - 4);

		time = index < acpm_debug->num_timestamps ?
			acpm_debug->timestamps[index] : 0;

		/* peritimer period: (1 * 256) / 24.576MHz*/
		time += count * acpm_period;

		dbg_snapshot_acpm(time, str, val);

		if (acpm_debug->debug_log_level == 1 || !log_level)
			pr_info("[ACPM_FW] : %llu id:%u, %s, %x\n", time, id, str, val);

		if (acpm_debug->log_buff_len == (rear + 1))
			rear = 0;
		else
			rear++;

		__raw_writel(rear, acpm_debug->log_buff_rear);
		front = __raw_readl(acpm_debug->log_buff_front);
	}

	if (acpm_stop_log_req)
		is_acpm_stop_log = true;

	spin_unlock_irqrestore(&acpm_debug->log_lock, flags);
}

void acpm_stop_log(void)
{
	if (!acpm_debug)
		return;

	acpm_stop_log_req = true;
	acpm_log_print();
}
EXPORT_SYMBOL_GPL(acpm_stop_log);

static void acpm_update_log(struct work_struct *work)
{
	acpm_log_print();
}

static void acpm_debug_logging(struct work_struct *work)
{
	acpm_log_print();
	timestamp_write();

	queue_delayed_work_on(0, update_log_wq, &acpm_debug->periodic_work,
			msecs_to_jiffies(acpm_debug->period));
}

static struct acpm_ipc_ch *acpm_ipc_find_channel(struct device_node *np)
{
	u32 req_ch_id;
	int i;

	if (!np)
		return ERR_PTR(-ENODEV);

	if (of_property_read_u32(np, "acpm-ipc-channel", &req_ch_id))
		return ERR_PTR(-ENOENT);

	/* Set last in acpm_ipc_probe(), so a user cannot see half of it */
	if (!smp_load_acquire(&acpm_ipc))
		return ERR_PTR(-EPROBE_DEFER);

	for (i = 0; i < acpm_ipc->num_channels; i++)
		if (acpm_ipc->channel[i].id == req_ch_id)
			return &acpm_ipc->channel[i];

	return ERR_PTR(-ENODEV);
}

int acpm_ipc_set_ch_mode(struct device_node *np, bool polling)
{
	struct acpm_ipc_ch *channel = acpm_ipc_find_channel(np);
	u32 reg;

	if (IS_ERR(channel))
		return PTR_ERR(channel);

	reg = __raw_readl(acpm_ipc->intr + INTMR1);
	reg &= ~(1U << channel->id);
	reg |= (u32)polling << channel->id;
	__raw_writel(reg, acpm_ipc->intr + INTMR1);

	channel->polling = polling;

	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_set_ch_mode);

int acpm_ipc_request_channel(struct device_node *np, ipc_callback handler,
		unsigned int *id, unsigned int *size)
{
	struct acpm_ipc_ch *channel = acpm_ipc_find_channel(np);
	struct callback_info *cb;

	if (IS_ERR(channel))
		return PTR_ERR(channel);

	*id = channel->id;
	*size = channel->tx_ch.size;

	if (handler) {
		cb = devm_kzalloc(acpm_ipc->dev, sizeof(struct callback_info),
				GFP_KERNEL);
		if (cb == NULL)
			return -ENOMEM;
		cb->ipc_callback = handler;
		cb->client = np;

		spin_lock(&channel->ch_lock);
		list_add(&cb->list, &channel->list);
		spin_unlock(&channel->ch_lock);
	}

	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_request_channel);

int acpm_ipc_release_channel(struct device_node *np, unsigned int channel_id)
{
	struct callback_info *cb, *found = NULL;
	struct acpm_ipc_ch *channel;

	if (!acpm_ipc || channel_id >= acpm_ipc->num_channels)
		return -ENODEV;

	channel = &acpm_ipc->channel[channel_id];

	/* Queue callbacks run under rx_lock; do not free one that is in use */
	spin_lock(&channel->rx_lock);
	spin_lock(&channel->ch_lock);
	list_for_each_entry(cb, &channel->list, list) {
		if (cb->client == np) {
			list_del(&cb->list);
			found = cb;
			break;
		}
	}
	spin_unlock(&channel->ch_lock);
	spin_unlock(&channel->rx_lock);

	if (found)
		devm_kfree(acpm_ipc->dev, found);

	return 0;
}
EXPORT_SYMBOL_GPL(acpm_ipc_release_channel);

static void acpm_run_callbacks(struct acpm_ipc_ch *channel)
{
	struct callback_info *cb;

	list_for_each_entry(cb, &channel->list, list)
		if (cb->ipc_callback)
			cb->ipc_callback(channel->cmd, channel->rx_ch.size);
}

/* Returns false once the answer to @cfg has been found and copied out */
static bool check_response(struct acpm_ipc_ch *channel, struct ipc_config *cfg)
{
	void __iomem *base = channel->rx_ch.base;
	unsigned int words = channel->rx_ch.size / 4;
	unsigned int size = channel->rx_ch.size;
	u32 head[ACPM_IPC_CMD_SIZE / 4];
	unsigned int front;
	unsigned int rear;
	unsigned int data;
	bool ret = true;
	unsigned int i;

	spin_lock(&channel->rx_lock);
	/* IPC command dequeue */
	front = __raw_readl(channel->rx_ch.front);
	rear = __raw_readl(channel->rx_ch.rear);

	if (front >= channel->rx_ch.len || rear >= channel->rx_ch.len)
		goto out;

	/* The message is in SRAM before the firmware moves the pointer */
	rmb();

	i = rear;

	while (i != front) {
		data = __raw_readl(base + size * i);
		data = (data >> ACPM_IPC_PROTOCOL_SEQ_NUM) & 0x3f;

		if (data == ((cfg->cmd[0] >> ACPM_IPC_PROTOCOL_SEQ_NUM) & 0x3f)) {
			__ioread32_copy(channel->cmd, base + size * i, words);
			memcpy(cfg->cmd, channel->cmd, size);

			/* i: target command, rear: another command
			 * 1. i index command dequeue
			 * 2. rear index command copy to i index position
			 * 3. incresed rear index
			 */
			if (i != rear) {
				__ioread32_copy(head, base + size * rear, words);
				__iowrite32_copy(base + size * i, head, words);
				wmb();
			}

			acpm_run_callbacks(channel);

			rear++;
			rear = rear % channel->rx_ch.len;

			__raw_writel(rear, channel->rx_ch.rear);
			front = __raw_readl(channel->rx_ch.front);

			if (rear == front) {
				__raw_writel((1U << channel->id), acpm_ipc->intr + INTCR1);
				if (rear != __raw_readl(channel->rx_ch.front))
					__raw_writel((1U << channel->id), acpm_ipc->intr + INTGR1);
			}
			ret = false;
			break;
		}
		i++;
		i = i % channel->rx_ch.len;
	}
out:
	spin_unlock(&channel->rx_lock);

	return ret;
}

static void dequeue_policy(struct acpm_ipc_ch *channel)
{
	unsigned int words = channel->rx_ch.size / 4;
	unsigned int front;
	unsigned int rear;

	/* No usable queue: see channel_init() */
	if (!channel->cmd)
		return;

	spin_lock(&channel->rx_lock);

	if (channel->type == TYPE_BUFFER) {
		__ioread32_copy(channel->cmd, channel->rx_ch.base, words);
		spin_unlock(&channel->rx_lock);
		/*
		 * As in stock 4.19 and the A18: the callbacks of a buffer
		 * channel run without rx_lock. The MIF request from the
		 * firmware (acpm_noti_mif_callback) updates a PM QoS request,
		 * which takes a mutex and may sleep. Only this irq thread
		 * writes channel->cmd of a buffer channel.
		 */
		acpm_run_callbacks(channel);
		return;
	}

	/* IPC command dequeue */
	front = __raw_readl(channel->rx_ch.front);
	rear = __raw_readl(channel->rx_ch.rear);

	while (rear != front) {
		if (front >= channel->rx_ch.len || rear >= channel->rx_ch.len)
			break;
		rmb();
		__ioread32_copy(channel->cmd,
				channel->rx_ch.base + channel->rx_ch.size * rear, words);

		acpm_run_callbacks(channel);

		if (channel->rx_ch.len == (rear + 1))
			rear = 0;
		else
			rear++;

		if (!channel->polling)
			complete(&channel->wait);

		__raw_writel(rear, channel->rx_ch.rear);
		front = __raw_readl(channel->rx_ch.front);
	}

	acpm_log_print();
	spin_unlock(&channel->rx_lock);
}

static irqreturn_t acpm_ipc_irq_handler(int irq, void *data)
{
	struct acpm_ipc_info *ipc = data;
	unsigned int status;
	int i;

	/* ACPM IPC INTERRUPT STATUS REGISTER */
	status = __raw_readl(ipc->intr + INTSR1);

	for (i = 0; i < ipc->num_channels; i++) {
		if (!ipc->channel[i].polling && (status & (1U << ipc->channel[i].id))) {
			/* ACPM IPC INTERRUPT PENDING CLEAR */
			__raw_writel(1U << ipc->channel[i].id, ipc->intr + INTCR1);
		}
	}

	ipc->intr_status = status;

	return IRQ_WAKE_THREAD;
}

static irqreturn_t acpm_ipc_irq_handler_thread(int irq, void *data)
{
	struct acpm_ipc_info *ipc = data;
	int i;

	for (i = 0; i < ipc->num_channels; i++)
		if (!ipc->channel[i].polling &&
				(ipc->intr_status & (1U << ipc->channel[i].id)))
			dequeue_policy(&ipc->channel[i]);

	return IRQ_HANDLED;
}

static void apm_interrupt_gen(unsigned int id)
{
	/* APM NVIC INTERRUPT GENERATE */
	writel((1U << id) << 16, acpm_ipc->intr + INTGR0);
}

static int enqueue_indirection_cmd(struct acpm_ipc_ch *channel,
		struct ipc_config *cfg)
{
	unsigned int front;
	unsigned int rear;
	unsigned int buf;
	bool timeout_flag = 0;

	if (cfg->indirection) {
		if (!cfg->indirection_base || cfg->indirection_size % 4 ||
				cfg->indirection_size > channel->tx_ch.d_buff_size)
			return -EINVAL;

		front = __raw_readl(channel->tx_ch.front);
		rear = __raw_readl(channel->tx_ch.rear);

		/* another indirection command check */
		while (rear != front) {
			buf = __raw_readl(channel->tx_ch.base + channel->tx_ch.size * rear);

			if (buf & (1 << ACPM_IPC_PROTOCOL_INDIRECTION)) {

				UNTIL_EQUAL(true, rear != __raw_readl(channel->tx_ch.rear),
						timeout_flag);

				if (timeout_flag) {
					acpm_log_print();
					return -ETIMEDOUT;
				}
				rear = __raw_readl(channel->tx_ch.rear);
			} else {
				if (channel->tx_ch.len == (rear + 1))
					rear = 0;
				else
					rear++;
			}
		}

		__iowrite32_copy(channel->tx_ch.direction, cfg->indirection_base,
				cfg->indirection_size / 4);
	}

	return 0;
}

static int acpm_wait_response(struct acpm_ipc_ch *channel, struct ipc_config *cfg,
		bool w_mode)
{
	u64 timeout, now;
	u32 retry_cnt = 0;

retry:
	timeout = sched_clock() + IPC_TIMEOUT;

	while (!(__raw_readl(acpm_ipc->intr + INTSR1) & (1U << channel->id)) ||
			check_response(channel, cfg)) {
		now = sched_clock();
		if (timeout < now) {
			if (retry_cnt > 5) {
				goto timed_out;
			} else if (retry_cnt > 0) {
				pr_err("acpm_ipc timeout retry %d now = %llu, timeout = %llu\n",
					retry_cnt, now, timeout);
				++retry_cnt;
				goto retry;
			} else {
				++retry_cnt;
				continue;
			}
		} else {
			if (w_mode)
				usleep_range(50, 100);
			else
				udelay(10);
		}
	}

	return 0;

timed_out:
	if (!check_response(channel, cfg))
		return 0;

	channel->failed = true;

	pr_err("%s Timeout error! now = %llu, timeout = %llu\n",
			__func__, now, timeout);
	pr_err("[ACPM] int_status:0x%x, ch_id: 0x%x\n",
			__raw_readl(acpm_ipc->intr + INTSR1),
			1U << channel->id);
	pr_err("[ACPM] queue, rx_rear:%u, rx_front:%u\n",
			__raw_readl(channel->rx_ch.rear),
			__raw_readl(channel->rx_ch.front));
	pr_err("[ACPM] queue, tx_rear:%u, tx_front:%u\n",
			__raw_readl(channel->tx_ch.rear),
			__raw_readl(channel->tx_ch.front));
	pr_err("[ACPM] channel %u is closed until the next boot\n", channel->id);

	acpm_debug->debug_log_level = 1;
	acpm_log_print();
	acpm_debug->debug_log_level = 0;

	return -ETIMEDOUT;
}

static int __acpm_ipc_send_data(unsigned int channel_id, struct ipc_config *cfg, bool w_mode)
{
	unsigned int front;
	unsigned int tmp_index;
	struct acpm_ipc_ch *channel;
	bool timeout_flag = 0;
	int ret;

	if (!acpm_ipc || channel_id >= acpm_ipc->num_channels || !cfg || !cfg->cmd)
		return -EIO;

	channel = &acpm_ipc->channel[channel_id];

	if (channel->failed)
		return -EIO;

	/* The callers' command arrays have four words */
	if (channel->tx_ch.size > ACPM_IPC_CMD_SIZE)
		return -EOPNOTSUPP;

	spin_lock(&channel->tx_lock);

	front = __raw_readl(channel->tx_ch.front);
	if (front >= channel->tx_ch.len) {
		spin_unlock(&channel->tx_lock);
		pr_err("[%s] bad tx pointer %u\n", __func__, front);
		return -EIO;
	}

	tmp_index = front + 1;

	if (tmp_index >= channel->tx_ch.len)
		tmp_index = 0;

	/* buffer full check */
	UNTIL_EQUAL(true, tmp_index != __raw_readl(channel->tx_ch.rear), timeout_flag);
	if (timeout_flag) {
		acpm_log_print();
		acpm_debug->debug_log_level = 1;
		spin_unlock(&channel->tx_lock);
		pr_err("[%s] tx buffer full! timeout!!!\n", __func__);
		return -ETIMEDOUT;
	}

	if (++channel->seq_num == 64)
		channel->seq_num = 1;

	cfg->cmd[0] &= ~(0x3fU << ACPM_IPC_PROTOCOL_SEQ_NUM);
	cfg->cmd[0] |= (channel->seq_num & 0x3f) << ACPM_IPC_PROTOCOL_SEQ_NUM;

	__iowrite32_copy(channel->tx_ch.base + channel->tx_ch.size * front, cfg->cmd,
			channel->tx_ch.size / 4);

	cfg->cmd[1] = 0;
	cfg->cmd[2] = 0;
	cfg->cmd[3] = 0;

	ret = enqueue_indirection_cmd(channel, cfg);
	if (ret) {
		pr_err("[ACPM] indirection command fail %d\n", ret);
		spin_unlock(&channel->tx_lock);
		return ret;
	}

	writel(tmp_index, channel->tx_ch.front);

	apm_interrupt_gen(channel->id);
	spin_unlock(&channel->tx_lock);

	if (channel->polling && cfg->response) {
		ret = acpm_wait_response(channel, cfg, w_mode);

		if (!is_acpm_stop_log)
			queue_work(update_log_wq, &acpm_debug->update_log_work);
	}

	return ret;
}

int acpm_ipc_send_data(unsigned int channel_id, struct ipc_config *cfg)
{
	return __acpm_ipc_send_data(channel_id, cfg, false);
}
EXPORT_SYMBOL_GPL(acpm_ipc_send_data);

int acpm_ipc_send_data_sync(unsigned int channel_id, struct ipc_config *cfg)
{
	struct acpm_ipc_ch *channel;
	int ret;

	if (!acpm_ipc || channel_id >= acpm_ipc->num_channels || !cfg)
		return -EIO;

	channel = &acpm_ipc->channel[channel_id];

	if (channel->polling || !cfg->response)
		return acpm_ipc_send_data(channel_id, cfg);

	/* One at a time: the completion does not say whose answer came in */
	mutex_lock(&channel->wait_lock);
	reinit_completion(&channel->wait);

	ret = acpm_ipc_send_data(channel_id, cfg);
	if (!ret && !wait_for_completion_timeout(&channel->wait, msecs_to_jiffies(50))) {
		pr_err("[%s] ipc_timeout!!!\n", __func__);
		ret = -ETIMEDOUT;
	}
	mutex_unlock(&channel->wait_lock);

	return ret;
}
EXPORT_SYMBOL_GPL(acpm_ipc_send_data_sync);

int acpm_ipc_send_data_lazy(unsigned int channel_id, struct ipc_config *cfg)
{
	return __acpm_ipc_send_data(channel_id, cfg, is_rt_dl_task_policy());
}
EXPORT_SYMBOL_GPL(acpm_ipc_send_data_lazy);

static int log_buffer_init(struct acpm_ipc_info *ipc, struct device_node *node)
{
	struct acpm_framework *fw = acpm_initdata;
	struct device *dev = ipc->dev;
	u32 num = 0, dump_base, dump_size;

	acpm_debug = devm_kzalloc(dev, sizeof(struct acpm_debug_info), GFP_KERNEL);
	if (!acpm_debug)
		return -ENOMEM;

	spin_lock_init(&acpm_debug->lock);
	spin_lock_init(&acpm_debug->log_lock);

	of_property_read_u32(node, "num-timestamps", &num);
	num = min_t(u32, num, ARRAY_SIZE(fw->timestamps));
	if (num && sram_range_ok(ipc, fw->ktime_index, 4)) {
		acpm_debug->timestamps = devm_kcalloc(dev, num,
				sizeof(unsigned long long), GFP_KERNEL);
		if (!acpm_debug->timestamps)
			return -ENOMEM;
		acpm_debug->num_timestamps = num;
		acpm_debug->time_index = ipc->sram_base + fw->ktime_index;
		acpm_debug->fw_timestamps = ipc->sram_base + ipc->initdata_base +
				offsetof(struct acpm_framework, timestamps);
	}

	/* An entry is a header, one or two words of text and a value */
	if (fw->log_entry_size >= 12 && fw->log_entry_size <= 16 &&
			!(fw->log_entry_size % 4) && fw->log_entry_len &&
			fw->log_entry_len <= ipc->sram_size / fw->log_entry_size &&
			sram_range_ok(ipc, fw->log_buf_rear, 4) &&
			sram_range_ok(ipc, fw->log_buf_front, 4) &&
			sram_range_ok(ipc, fw->log_data,
				fw->log_entry_size * fw->log_entry_len)) {
		acpm_debug->log_buff_rear = ipc->sram_base + fw->log_buf_rear;
		acpm_debug->log_buff_front = ipc->sram_base + fw->log_buf_front;
		acpm_debug->log_buff_base = ipc->sram_base + fw->log_data;
		acpm_debug->log_buff_len = fw->log_entry_len;
		acpm_debug->log_buff_size = fw->log_entry_size;
	} else {
		dev_warn(dev, "firmware log not usable: %u entries of %u at 0x%x\n",
				fw->log_entry_len, fw->log_entry_size, fw->log_data);
	}

	of_property_read_u32(node, "debug-log-level", &acpm_debug->debug_log_level);
	of_property_read_u32(node, "logging-period", &acpm_debug->period);

	if (!of_property_read_u32(node, "dram-dump-base", &dump_base) &&
	    !of_property_read_u32(node, "dump-size", &dump_size))
		dbg_snapshot_add_bl_item_info("acpm_sram", dump_base, dump_size);

	return 0;
}

static int queue_init(struct acpm_ipc_info *ipc, struct buff_info *q, u32 rear,
		u32 front, u32 base, const struct channel_info *ch)
{
	if (!ch->q_len || !ch->q_elem_size || ch->q_elem_size % 4 ||
			ch->q_elem_size > ipc->sram_size ||
			ch->q_len > ipc->sram_size / ch->q_elem_size ||
			!sram_range_ok(ipc, rear, 4) || !sram_range_ok(ipc, front, 4) ||
			!sram_range_ok(ipc, base, ch->q_len * ch->q_elem_size))
		return -EINVAL;

	q->size = ch->q_elem_size;
	q->len = ch->q_len;
	q->rear = ipc->sram_base + rear;
	q->front = ipc->sram_base + front;
	q->base = ipc->sram_base + base;

	return 0;
}

static int channel_init(struct acpm_ipc_info *ipc)
{
	struct acpm_ipc_ch *channel;
	struct ipc_channel ipc_ch;
	unsigned int mask = 0;
	int i;

	ipc->num_channels = acpm_initdata->ipc_ap_max;
	if (!ipc->num_channels || ipc->num_channels > 32 ||
			!sram_range_ok(ipc, acpm_initdata->ipc_channels,
				ipc->num_channels * sizeof(ipc_ch))) {
		dev_err(ipc->dev, "bad firmware header: %u channels at 0x%x\n",
				ipc->num_channels, acpm_initdata->ipc_channels);
		return -EINVAL;
	}

	ipc->channel = devm_kcalloc(ipc->dev, ipc->num_channels,
			sizeof(struct acpm_ipc_ch), GFP_KERNEL);
	if (!ipc->channel)
		return -ENOMEM;

	for (i = 0; i < ipc->num_channels; i++) {
		channel = &ipc->channel[i];

		memcpy_fromio(&ipc_ch, ipc->sram_base + acpm_initdata->ipc_channels +
				i * sizeof(ipc_ch), sizeof(ipc_ch));

		init_completion(&channel->wait);
		spin_lock_init(&channel->rx_lock);
		spin_lock_init(&channel->tx_lock);
		spin_lock_init(&channel->ch_lock);
		mutex_init(&channel->wait_lock);
		INIT_LIST_HEAD(&channel->list);

		/* Users pass the channel's number, which is also its index here */
		if (ipc_ch.id != i) {
			dev_warn(ipc->dev, "channel %d has the number %u, not usable\n",
					i, ipc_ch.id);
			channel->id = U32_MAX;
			channel->polling = true;	/* keeps the irq handler off it */
			channel->failed = true;
			continue;
		}

		channel->polling = ipc_ch.ap_poll;
		channel->id = ipc_ch.id;
		channel->type = ipc_ch.type;
		mask |= (u32)channel->polling << channel->id;

		/*
		 * What the firmware sends (tx) is what we receive (rx). A queue
		 * that makes no sense closes that channel only.
		 */
		if (queue_init(ipc, &channel->rx_ch, ipc_ch.ch.tx_rear,
				ipc_ch.ch.tx_front, ipc_ch.ch.tx_base, &ipc_ch.ch) ||
		    queue_init(ipc, &channel->tx_ch, ipc_ch.ch.rx_rear,
				ipc_ch.ch.rx_front, ipc_ch.ch.rx_base, &ipc_ch.ch)) {
			dev_warn(ipc->dev, "channel %d: %u entries of %u bytes, not usable\n",
					i, ipc_ch.ch.q_len, ipc_ch.ch.q_elem_size);
			memset(&channel->rx_ch, 0, sizeof(channel->rx_ch));
			memset(&channel->tx_ch, 0, sizeof(channel->tx_ch));
			channel->failed = true;
			continue;
		}

		if (sram_range_ok(ipc, ipc_ch.ch.rx_indr_buf, ipc_ch.ch.rx_indr_buf_size)) {
			channel->tx_ch.d_buff_size = ipc_ch.ch.rx_indr_buf_size;
			channel->tx_ch.direction = ipc->sram_base + ipc_ch.ch.rx_indr_buf;
		}

		channel->cmd = devm_kzalloc(ipc->dev, channel->tx_ch.size, GFP_KERNEL);
		if (!channel->cmd)
			return -ENOMEM;

		dev_info(ipc->dev, "channel %d: type %u, %u x %u bytes, %s\n", i,
				channel->type, channel->tx_ch.len, channel->tx_ch.size,
				channel->polling ? "polled" : "interrupt");
	}

	__raw_writel(mask, ipc->intr + INTMR1);

	return 0;
}

static int acpm_ipc_die_handler(struct notifier_block *nb,
		unsigned long l, void *buf)
{
	if (!acpm_stop_log_req)
		acpm_stop_log();
	return NOTIFY_DONE;
}

static struct notifier_block nb_panic_block = {
	.notifier_call = acpm_ipc_die_handler,
	.priority = INT_MAX,
};

int acpm_ipc_probe(struct platform_device *pdev)
{
	struct device_node *node = pdev->dev.of_node;
	struct acpm_ipc_info *ipc;
	struct resource *res;
	int ret;

	if (!node) {
		dev_err(&pdev->dev, "driver doesnt support non-dt devices\n");
		return -ENODEV;
	}

	ipc = devm_kzalloc(&pdev->dev, sizeof(struct acpm_ipc_info), GFP_KERNEL);
	if (!ipc)
		return -ENOMEM;

	ipc->dev = &pdev->dev;

	ipc->irq = platform_get_irq(pdev, 0);
	if (ipc->irq < 0)
		return ipc->irq;

	ipc->intr = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(ipc->intr))
		return PTR_ERR(ipc->intr);

	ipc->sram_base = devm_platform_get_and_ioremap_resource(pdev, 1, &res);
	if (IS_ERR(ipc->sram_base))
		return PTR_ERR(ipc->sram_base);
	ipc->sram_size = resource_size(res);

	ret = of_property_read_u32(node, "initdata-base", &ipc->initdata_base);
	if (ret) {
		dev_err(&pdev->dev, "Parsing initdata_base failed.\n");
		return ret;
	}
	if (ipc->initdata_base % 8 || !sram_range_ok(ipc, ipc->initdata_base,
				sizeof(struct acpm_framework)))
		return -EINVAL;

	acpm_initdata = devm_kzalloc(&pdev->dev, sizeof(struct acpm_framework), GFP_KERNEL);
	if (!acpm_initdata)
		return -ENOMEM;
	memcpy_fromio(acpm_initdata, ipc->sram_base + ipc->initdata_base,
			sizeof(struct acpm_framework));
	acpm_srambase = ipc->sram_base;

	ret = log_buffer_init(ipc, node);
	if (ret)
		return ret;

	ret = channel_init(ipc);
	if (ret)
		return ret;

	update_log_wq = alloc_workqueue("%s", __WQ_LEGACY | WQ_MEM_RECLAIM | WQ_UNBOUND | __WQ_ORDERED,
			1, "acpm_update_log");
	if (!update_log_wq)
		return -ENOMEM;
	INIT_WORK(&acpm_debug->update_log_work, acpm_update_log);
	INIT_DELAYED_WORK(&acpm_debug->periodic_work, acpm_debug_logging);

	ret = devm_request_threaded_irq(&pdev->dev, ipc->irq, acpm_ipc_irq_handler,
			acpm_ipc_irq_handler_thread,
			IRQF_ONESHOT,
			dev_name(&pdev->dev), ipc);
	if (ret) {
		dev_err(&pdev->dev, "failed to register acpm_ipc interrupt:%d\n", ret);
		destroy_workqueue(update_log_wq);
		return ret;
	}

	/* From here on other drivers can use the channels */
	smp_store_release(&acpm_ipc, ipc);

	if (acpm_debug->period)
		queue_delayed_work_on(0, update_log_wq, &acpm_debug->periodic_work,
				msecs_to_jiffies(acpm_debug->period));

	atomic_notifier_chain_register(&panic_notifier_list, &nb_panic_block);

	dev_info(&pdev->dev, "acpm_ipc probe done.\n");
	return 0;
}
