#include "../comm/shub_comm.h"
#include "../debug/shub_dump.h"
#include "../debug/shub_mini_dump.h"
#include "../sensorhub/shub_device.h"
#include "../utility/shub_utility.h"

#include <soc/samsung/exynos/nanohub.h>
#include <linux/sched.h>
#include <linux/sched/rt.h>
#include <linux/sched/prio.h>
#include <linux/sched/signal.h>
#include <uapi/linux/sched/types.h>
#include <linux/kthread.h>

struct contexthub_notifier_block chub_state_nb;
struct notifier_block chub_ipc_nb;
struct notifier_block chub_dump_nb;

static atomic_t chub_state;
static atomic_t shutdown_state;

extern int contexthub_reset_call(void);
extern int contexthub_poweron_call(void);
extern int contexthub_ipc_write_call(uint8_t *tx, int length, int timeout);
extern void get_chub_current_sram_dump(void);
extern u32 ipc_get_chub_mem_size(void);

wait_queue_head_t kthread_wait;

struct packet_node {
	struct contexthub_ipc_data *packet;
	struct list_head list;
};

static LIST_HEAD(packet_list);
static DEFINE_SPINLOCK(list_lock);

static struct work_struct packet_work;
static struct workqueue_struct *packet_workqueue;

/* ref. nanohub/chub.h */
#define	CHUB_ERR_ITMON		1 /* ITMON by CHUB */
#define	CHUB_ERR_S2MPU		2 /* S2MPU by CHUB */
#define CHUB_ERR_FW_FAULT	3 /* CSP_FAULT by CHUB */

static void shub_handle_packet(struct work_struct *work)
{
	struct packet_node *node, *temp;
	struct list_head temp_list;
	unsigned long flag;

	INIT_LIST_HEAD(&temp_list);

	spin_lock_irqsave(&list_lock, flag);
	list_splice_init(&packet_list, &temp_list);
	spin_unlock_irqrestore(&list_lock, flag);

	list_for_each_entry_safe(node, temp, &temp_list, list) {
		list_del(&node->list);
		handle_packet(node->packet->data, node->packet->size);
		kfree(node->packet->data);
		kfree(node->packet);
		kfree(node);
	}
}

void shub_dump_write_file(void *dump_data, int dump_size, int err_type)
{
	struct shub_data_t *data = get_shub_data();
	int dump_type;

	if (err_type == 0 && data->reset_type < RESET_TYPE_MAX)
		dump_type = DUMP_TYPE_BASE + data->reset_type;
	else
		dump_type = err_type;

	if (dump_type == 0 || dump_type == CHUB_ERR_FW_FAULT || dump_type == CHUB_ERR_ITMON
		|| dump_type == CHUB_ERR_S2MPU || dump_type >= DUMP_TYPE_BASE)
		write_shub_dump_file((char *)dump_data, dump_size, dump_type, 1);
	else
		shub_infof("skip save dump file : dump_type : %d", dump_type);
}

/*
	this is called when chub state is chagned if state != CHUB_FW_ST_INVAL
*/
static int contexthub_notifier(struct contexthub_notifier_block *nb)
{

	atomic_set(&chub_state, nb->state);
	shub_infof("chub st %d", (int)nb->state);

	if (nb->state == CHUB_FW_ST_POWERON) { // after power on
		queue_refresh_task();
	} else if (nb->state == CHUB_FW_ST_OFF) { // start reset
		sensorhub_stop();
	} else if (nb->state == CHUB_FW_ST_ON) { // end reset
		queue_refresh_task();
	}
	return 0;
}

static int contexthub_ipc_notifier(struct notifier_block *nb, unsigned long val, void *data)
{
	struct shub_data_t *shub_data = get_shub_data();
	struct contexthub_ipc_data *ipc_data = (struct contexthub_ipc_data *)data;
	struct packet_node *node;
	unsigned long flag;

	if (!shub_data || !shub_data->is_probe_done) {
		shub_infof("shub is not working");
		return -EINVAL;
	}

	node = kmalloc(sizeof(struct packet_node), GFP_ATOMIC);
	if (!node) {
		shub_errf("fail to alloc memory for packet_node");
		return -ENOMEM;
	}

	node->packet = kmalloc(sizeof(struct contexthub_ipc_data), GFP_ATOMIC);
	if (!node->packet) {
		shub_errf("fail to alloc memory for packet");
		kfree(node);
		return -ENOMEM;
	}

	node->packet->size = ipc_data->size;
	node->packet->data = kmalloc(node->packet->size, GFP_ATOMIC);
	if (!node->packet->data) {
		shub_errf("fail to alloc memory for packet buffer size %d", node->packet->size);
		kfree(node->packet);
		kfree(node);
		return -ENOMEM;
	}

	memcpy_fromio(node->packet->data, ipc_data->data, ipc_data->size);

	INIT_LIST_HEAD(&node->list);

	spin_lock_irqsave(&list_lock, flag);
	list_add_tail(&node->list, &packet_list);
	spin_unlock_irqrestore(&list_lock, flag);

	if (!atomic_read(&shutdown_state) && packet_workqueue) {
		queue_work(packet_workqueue, &packet_work);
	}

	return 0;
}

static int contexthub_dump_notifier(struct notifier_block *nb, unsigned long val, void *data)
{
	struct contexthub_dump *dump_data = (struct contexthub_dump *)data;

	shub_dump_write_file(dump_data->dump, dump_data->size, dump_data->reason);

	if (dump_data->reason == CHUB_ERR_FW_FAULT) {
		shub_write_mini_dump(dump_data->mini_dump, strlen(dump_data->mini_dump), false);
	}

	return 0;
}

int sensorhub_probe(void)
{
	atomic_set(&chub_state, CHUB_FW_ST_INVAL);
	atomic_set(&shutdown_state, 0);

	/* chub power & reset notifier */
	chub_state_nb.subsystem = "CHUB";
	chub_state_nb.notifier_call = contexthub_notifier;
	contexthub_notifier_register(&chub_state_nb);

	chub_ipc_nb.notifier_call = contexthub_ipc_notifier;
	contexthub_ipc_notifier_register(&chub_ipc_nb);

	chub_dump_nb.notifier_call = contexthub_dump_notifier;
	contexthub_dump_notifier_register(&chub_dump_nb);

	INIT_LIST_HEAD(&packet_list);

	INIT_WORK(&packet_work, shub_handle_packet);
	packet_workqueue = create_singlethread_workqueue("shub_packet_workqueue");

	enable_sensor_vdd();

	return 0;
}

int sensorhub_comms_write(u8 *buf, int length)
{
	int ret;

	ret = contexthub_ipc_write_call(buf, length, 0);
	if (ret == 0) {
		shub_errf("fail %d", ret);
		ret = -EIO;
	}
	return ret;
}

int sensorhub_reset(void)
{
	int ret;

	if (atomic_read(&chub_state) == CHUB_FW_ST_INVAL) { /* chub is no power status*/
		ret = contexthub_poweron_call();
	} else
		ret = contexthub_reset_call();
	return ret;
}

void sensorhub_save_ram_dump(void)
{
	get_chub_current_sram_dump();
}

bool sensorhub_is_working(void)
{
	if (atomic_read(&chub_state) == CHUB_FW_ST_POWERON || atomic_read(&chub_state) == CHUB_FW_ST_ON)
		return true;
	else
		return false;
}

int sensorhub_refresh_func(void)
{
	return 0;
}

int sensorhub_shutdown(void)
{
	atomic_set(&shutdown_state, 1);

	/* Unregister notifiers to prevent calls after shutdown */
	shub_infof("Unregistering notifiers");
	contexthub_ipc_notifier_unregister(&chub_ipc_nb);
	contexthub_dump_notifier_unregister(&chub_dump_nb);

	shub_infof("Canceling pending works and destroying workqueue");
	cancel_work_sync(&packet_work);
	destroy_workqueue(packet_workqueue);
	packet_workqueue = NULL;

	return 0;
}

void sensorhub_fs_ready(void)
{
	if (contexthub_poweron_call())
		shub_errf("contexthub power on failed");
	else {
		chub_state_nb.state = CHUB_FW_ST_POWERON;
		atomic_set(&chub_state, CHUB_FW_ST_POWERON);
		queue_refresh_task();
	}
}

int sensorhub_get_dump_size(void)
{
	return ipc_get_chub_mem_size();
}
