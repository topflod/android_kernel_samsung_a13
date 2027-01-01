/*
 * Core Exynos Mobile Scheduler
 *
 * Copyright (C) 2018 Samsung Electronics Co., Ltd
 * Park Bumgyu <bumgyu.park@samsung.com>
 */

#include <linux/pm_qos.h>
#include <linux/platform_device.h>
#include <linux/miscdevice.h>

#include "../sched.h"
#include "ems.h"

#define CREATE_TRACE_POINTS
#include <trace/events/ems.h>
#include <trace/events/ems_debug.h>

#include <dt-bindings/soc/samsung/ems.h>

/******************************************************************************
 * panic handler for scheduler debugging                                      *
 ******************************************************************************/
static inline void print_task_info(struct task_struct *p)
{
	pr_info("\t\tcomm=%s pid=%d prio=%d isa=%s cpus_ptr=%*pbl\n",
		p->comm, p->pid, p->prio,
		test_ti_thread_flag(&p->thread_info, TIF_32BIT)
		? "32bit" : "64bit",
		cpumask_pr_args(p->cpus_ptr));
}

static int ems_panic_notifier_call(struct notifier_block *nb,
				   unsigned long l, void *buf)
{
	int cpu;
	struct rq *rq;

	pr_info("[SCHED-SNAPSHOT]\n");
	for_each_possible_cpu(cpu) {
		struct task_struct *curr, *p, *temp;
		struct plist_head *head;
		struct rb_node *next_node;

		if (!cpu_active(cpu)) {
			pr_info("cpu%d: offline\n", cpu);
			continue;
		}

		pr_info("<cpu%d>\n", cpu);

		rq = cpu_rq(cpu);

		pr_info("\tcurr:\n");
		curr = rq->curr;
		print_task_info(curr);

		if (list_empty(&rq->cfs_tasks))
			pr_info("\tcfs: no task\n");
		else {
			pr_info("\tcfs:\n");
			list_for_each_entry(p, &rq->cfs_tasks, se.group_node) {
				if (curr == p)
					continue;
				print_task_info(p);
			}
		}

		head = &rq->rt.pushable_tasks;
		if (plist_head_empty(head))
			pr_info("\trt: no task\n");
		else {
			pr_info("\t rt:\n");
			plist_for_each_entry_safe(p, temp, head, pushable_tasks)
				print_task_info(p);
		}

		if (RB_EMPTY_ROOT(&rq->dl.pushable_dl_tasks_root.rb_root))
			pr_info("\tdl: no task\n");
		else {
			pr_info("\t dl:\n");
			next_node = rq->dl.pushable_dl_tasks_root.rb_leftmost;
			while (next_node) {
				p = rb_entry(next_node, struct task_struct,
							pushable_dl_tasks);
				print_task_info(p);
				/* the 5.10 driver took the first task again here, forever */
				next_node = rb_next(next_node);
			}
		}

		pr_info("\n");
	}

	return 0;
}

static struct notifier_block ems_panic_nb = {
	.notifier_call = ems_panic_notifier_call,
	.priority = INT_MIN,
};

struct pe_list *pe_list;
static int num_of_list;

struct pe_list *get_pe_list(int index)
{
	if (unlikely(!pe_list))
		return NULL;

	if (index >= num_of_list)
		return NULL;

	return &pe_list[index];
}

int get_pe_list_size(void)
{
	return num_of_list;
}

/******************************************************************************
 * IOCTL interface                                                            *
 ******************************************************************************/
struct ems_bridge {
	int					req_count;
	wait_queue_head_t			ioctl_wq;

	struct file_operations			fops;
	struct miscdevice			miscdev;
};
static struct ems_bridge *bridge;

static ssize_t
ems_fops_read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos)
{
	return count;
}

static __poll_t
ems_fops_poll(struct file *filp, struct poll_table_struct *wait)
{
	__poll_t mask = 0;

	poll_wait(filp, &bridge->ioctl_wq, wait);

	/* To manage kernel side request */
	if (bridge->req_count > 0)
		mask = EPOLLIN | EPOLLRDNORM;

	return mask;
}

static long
ems_fops_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	int ret = 0;
	unsigned long size;

	switch (cmd) {
	case EMS_IOCTL_R_ECS_DOMAIN_COUNT:
	{
		int __user *user_count;
		int ecs_domain_count;

		size = sizeof(int);

		user_count = (int __user *)arg;
		if (!access_ok(user_count, size)) {
			ret = -EFAULT;
			break;
		}

		/* Get the number of domains in ECS. */
		ecs_domain_count = ecs_ioctl_get_domain_count();

		if (copy_to_user(user_count, &ecs_domain_count, size)) {
			pr_warn("EMS: EMS_IOCTL_R_ECS_DOMAIN_COUNT doesn't work\n");
			ret = -EFAULT;
		}

		break;
	}
	case EMS_IOCTL_R_ECS_DOMAIN_INFO:
	{
		struct ems_ioctl_ecs_domain_info __user *user_info;
		struct ems_ioctl_ecs_domain_info *ecs_domain_info;

		size = sizeof(struct ems_ioctl_ecs_domain_info);

		user_info = (struct ems_ioctl_ecs_domain_info __user *)arg;
		if (!access_ok(user_info, size)) {
			ret = -EFAULT;
			break;
		}

		ecs_domain_info = kzalloc(size, GFP_KERNEL);
		if (!ecs_domain_info) {
			pr_err("EMS: EMS_IOCTL_R_ECS_DOMAIN_INFO alloc failed\n");
			ret = -ENOMEM;
			break;
		}

		/*
		 * Get domain info from ECS.
		 *
		 * NOTE: target domain should be delieved before this cmd.
		 */
		ecs_ioctl_get_ecs_domain_info(ecs_domain_info);

		if (copy_to_user(user_info, ecs_domain_info, size)) {
			pr_warn("EMS: EMS_IOCTL_R_ECS_DOMAIN_INFO doesn't work\n");
			ret = -EFAULT;
		}

		kfree(ecs_domain_info);

		break;
	}
	case EMS_IOCTL_W_ECS_TARGET_DOMAIN_ID:
	{
		unsigned int __user *user_target_domain_id;
		unsigned int target_domain_id;

		size = sizeof(unsigned int);

		user_target_domain_id = (unsigned int __user *)arg;
		if (!access_ok(user_target_domain_id, size)) {
			ret = -EFAULT;
			break;
		}

		if (copy_from_user(&target_domain_id, user_target_domain_id, size)) {
			pr_warn("EMS: EMS_IOCTL_W_ECS_TARGET_DOMAIN_ID doesn't work\n");
			ret = -EFAULT;
			break;
		}

		/* Notify traget domain from user to ECS */
		ecs_ioctl_set_target_domain(target_domain_id);

		break;
	}
	case EMS_IOCTL_W_ECS_TARGET_STAGE_ID:
	{
		unsigned int __user *user_target_stage_id;
		unsigned int target_stage_id;

		size = sizeof(unsigned int);

		user_target_stage_id = (unsigned int __user *)arg;
		if (!access_ok(user_target_stage_id, size)) {
			ret = -EFAULT;
			break;
		}

		if (copy_from_user(&target_stage_id, user_target_stage_id, size)) {
			pr_warn("EMS: EMS_IOCTL_W_ECS_TARGET_STAGE_ID doesn't work\n");
			ret = -EFAULT;
			break;
		}

		/* Notify traget stage from user to ECS */
		ecs_ioctl_set_target_stage(target_stage_id);

		break;
	}
	case EMS_IOCTL_W_ECS_STAGE_THRESHOLD:
	{
		unsigned int __user *user_threshold;
		unsigned int threshold;

		size = sizeof(unsigned int);

		user_threshold = (unsigned int __user *)arg;
		if (!access_ok(user_threshold, size)) {
			ret = -EFAULT;
			break;
		}

		if (copy_from_user(&threshold, user_threshold, size)) {
			pr_warn("EMS: EMS_IOCTL_W_ECS_STAGE_THRESHOLD doesn't work\n");
			ret = -EFAULT;
			break;
		}

		/*
		 * Notify threshold for a stage in a domain to ECS
		 *
		 * NOTE: target domain and stage should be delieved before this cmd.
		 */
		ecs_ioctl_set_stage_threshold(threshold);

		break;
	}
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static int ems_fops_release(struct inode *node, struct file *filp)
{
	return 0;
}

static int ems_register_misc_device(void)
{
	int ret;
	struct file_operations *fops = &bridge->fops;
	struct miscdevice *miscdev = &bridge->miscdev;

	fops->owner		= THIS_MODULE;
	fops->read		= ems_fops_read;
	fops->poll		= ems_fops_poll;
	fops->unlocked_ioctl	= ems_fops_ioctl;
	fops->compat_ioctl	= ems_fops_ioctl;
	fops->release		= ems_fops_release;

	miscdev->minor		= MISC_DYNAMIC_MINOR;
	miscdev->name		= "ems";
	miscdev->fops		= fops;

	ret = misc_register(miscdev);
	if (ret) {
		pr_err("ems couldn't register misc device %d!", ret);
		return ret;
	}

	return 0;
}

static int ems_init_ioctl(void)
{
	bridge = kzalloc(sizeof(struct ems_bridge), GFP_KERNEL);
	if (!bridge) {
		pr_err("Failed to allocate bridge\n");
		return -ENOMEM;
	}

	bridge->req_count = 0;
	init_waitqueue_head(&bridge->ioctl_wq);

	ems_register_misc_device();

	return 0;
}

/******************************************************************************
 * cpufreq notifier                                                           *
 ******************************************************************************/
static cpumask_var_t cpus_to_visit;
static void parsing_done_workfn(struct work_struct *work);
static DECLARE_WORK(parsing_done_work, parsing_done_workfn);
static void cpumask_speed_init(void);

static int ems_cpufreq_policy_notify_callback(struct notifier_block *nb,
					unsigned long val, void *data)
{
	struct cpufreq_policy *policy = data;

	if (val != CPUFREQ_CREATE_POLICY)
		return 0;

	cpumask_andnot(cpus_to_visit, cpus_to_visit, policy->related_cpus);

	et_init_table(policy);
	fv_init_table(policy);

	if (cpumask_empty(cpus_to_visit)) {
		emstune_ontime_init();

		pr_debug("ems: energy: init energy table done\n");
		schedule_work(&parsing_done_work);
	}

	/*
	 * The capacities come from the energy tables, built here one group
	 * at a time, so the slowest and fastest CPUs are known only now. At
	 * probe time every CPU still had 1024, and both masks held all of
	 * them. Cores 4-7 of the A13 have a higher top clock than 0-3.
	 */
	cpumask_speed_init();

	return 0;
}

static struct notifier_block ems_cpufreq_policy_notifier = {
	.notifier_call = ems_cpufreq_policy_notify_callback,
	.priority = INT_MIN,
};

static void parsing_done_workfn(struct work_struct *work)
{
	cpufreq_unregister_notifier(&ems_cpufreq_policy_notifier,
					 CPUFREQ_POLICY_NOTIFIER);
	free_cpumask_var(cpus_to_visit);
}

static void ems_init_cpufreq_notifier(void)
{
	if (!alloc_cpumask_var(&cpus_to_visit, GFP_KERNEL))
		return;

	cpumask_copy(cpus_to_visit, cpu_possible_mask);

	if (cpufreq_register_notifier(&ems_cpufreq_policy_notifier,
					CPUFREQ_POLICY_NOTIFIER))
		free_cpumask_var(cpus_to_visit);
}

/******************************************************************************
 * common function for ems                                                    *
 ******************************************************************************/
int get_sched_class(struct task_struct *p)
{
	const struct sched_class *class = p->sched_class;

	if (class == &fair_sched_class)
		return EMS_SCHED_FAIR;
	if (class == &rt_sched_class)
		return EMS_SCHED_RT;
	if (class == &idle_sched_class)
		return EMS_SCHED_IDLE;
	if (class == &dl_sched_class)
		return EMS_SCHED_DL;
	if (class == &stop_sched_class)
		return EMS_SCHED_STOP;

	return 1 << NUM_OF_SCHED_CLASS;
}

/*
 * Samsung's code took the number of a group for its place in enum task_cgroup.
 * That only fits while init creates exactly these groups in this order, and
 * newer Android versions have more of them. So go by the name, once per group.
 */
static const struct {
	const char	*name;
	int		idx;
} cpuctl_groups[] = {
	{ "foreground",		CGROUP_FOREGROUND },
	{ "foreground_window",	CGROUP_FOREGROUND },
	{ "background",		CGROUP_BACKGROUND },
	{ "dex2oat",		CGROUP_BACKGROUND },
	{ "top-app",		CGROUP_TOPAPP },
	{ "rt",			CGROUP_RT },
	{ "system",		CGROUP_SYSTEM },
	{ "system-background",	CGROUP_SYSTEM_BACKGROUND },
	{ "nnapi-hal",		CGROUP_NNAPI_HAL },
	{ "camera-daemon",	CGROUP_CAMERA_DAEMON },
	{ "midground",		CGROUP_MIDGROUND },
};

#define CSS_GROUPS	64
static u8 css_group[CSS_GROUPS];	/* by css->id: place in the enum + 1, 0 = not looked up */

static int cpuctl_find_group(struct cgroup_subsys_state *css)
{
	const char *name;
	int i;

	if (!css->parent)
		return CGROUP_ROOT;

	/* a group inside of another one counts as the outer one */
	while (css->parent->parent)
		css = css->parent;

	name = css->cgroup->kn->name;
	for (i = 0; i < ARRAY_SIZE(cpuctl_groups); i++) {
		if (!strcmp(name, cpuctl_groups[i].name))
			return cpuctl_groups[i].idx;
	}

	/* if customer add new group, use the last group */
	return CGROUP_COUNT - 1;
}

int cpuctl_task_group_idx(struct task_struct *p)
{
	int idx;
	struct cgroup_subsys_state *css;

	rcu_read_lock();
	css = task_css(p, cpu_cgrp_id);
	idx = css->id < CSS_GROUPS ? READ_ONCE(css_group[css->id]) - 1 : -1;
	if (idx < 0) {
		idx = cpuctl_find_group(css);
		if (css->id < CSS_GROUPS)
			WRITE_ONCE(css_group[css->id], idx + 1);
	}
	rcu_read_unlock();

	return idx;
}

/* the CPUs of the cluster: core_sibling covers the whole SoC in this kernel */
const struct cpumask *ems_coregroup_mask(int cpu)
{
	return &cpu_topology[cpu].cluster_sibling;
}

struct cpumask slowest_mask;
struct cpumask fastest_mask;

const struct cpumask *cpu_slowest_mask(void)
{
	return &slowest_mask;
}

const struct cpumask *cpu_fastest_mask(void)
{
	return &fastest_mask;
}

static void cpumask_speed_init(void)
{
	int cpu;
	unsigned long min_cap = ULONG_MAX, max_cap = 0;
	struct cpumask slowest, fastest;

	cpumask_clear(&slowest);
	cpumask_clear(&fastest);

	for_each_cpu(cpu, cpu_possible_mask) {
		unsigned long cap;

		cap = capacity_cpu_orig(cpu);
		if (cap < min_cap)
			min_cap = cap;
		if (cap > max_cap)
			max_cap = cap;
	}

	for_each_cpu(cpu, cpu_possible_mask) {
		unsigned long cap;

		cap = capacity_cpu_orig(cpu);
		if (cap == min_cap)
			cpumask_set_cpu(cpu, &slowest);
		if (cap == max_cap)
			cpumask_set_cpu(cpu, &fastest);
	}

	/* readers never see an empty mask */
	cpumask_copy(&slowest_mask, &slowest);
	cpumask_copy(&fastest_mask, &fastest);
}

static void qjump_rq_list_init(void)
{
	int cpu;

	for_each_cpu(cpu, cpu_possible_mask) {
		INIT_LIST_HEAD(ems_qjump_list(cpu_rq(cpu)));
		ems_rq_nr_prio_tex(cpu_rq(cpu)) = 0;
		ems_rq_nr_launch(cpu_rq(cpu)) = 0;
	}
}

static void pe_list_init(void)
{
	struct device_node *dn, *child;
	int index = 0;

	dn = of_find_node_by_path("/ems/pe-list");
	if (!dn) {
		pr_err("%s: Fail to get pe-list node\n", __func__);
		return;
	}

	num_of_list = of_get_child_count(dn);
	if (num_of_list == 0)
		return;

	pe_list = kmalloc_array(num_of_list, sizeof(struct pe_list), GFP_KERNEL);

	for_each_child_of_node(dn, child) {
		struct pe_list *pl = &pe_list[index++];
		const char *buf[VENDOR_NR_CPUS];
		int i;

		pl->num_of_cpus = of_property_count_strings(child, "cpus");
		if (pl->num_of_cpus == 0)
			continue;

		pl->cpus = kmalloc_array(pl->num_of_cpus, sizeof(struct cpumask), GFP_KERNEL);

		of_property_read_string_array(child, "cpus", buf, pl->num_of_cpus);
		for (i = 0; i < pl->num_of_cpus; i++)
			cpulist_parse(buf[i], &pl->cpus[i]);
	}
}

static struct kobject *ems_kobj;
int send_uevent(char *msg)
{
	char *envp[] = { msg, NULL };
	int ret;

	ret = kobject_uevent_env(ems_kobj, KOBJ_CHANGE, envp);
	if (ret)
		pr_warn("%s: Failed to send uevent\n", __func__);

	return ret;
}

void detach_task(struct rq *src_rq, struct rq *dst_rq, struct task_struct *p)
{
	deactivate_task(src_rq, p, DEQUEUE_NOCLOCK);
	set_task_cpu(p, dst_rq->cpu);
}

int detach_one_task(struct rq *src_rq, struct rq *dst_rq,
					struct task_struct *target)
{
	struct task_struct *p, *n;

	list_for_each_entry_safe(p, n, &src_rq->cfs_tasks, se.group_node) {
		if (p != target)
			continue;

		if (!can_migrate(p, dst_rq->cpu))
			break;

		update_rq_clock(src_rq);
		detach_task(src_rq, dst_rq, p);
		return 1;
	}

	return 0;
}

void attach_task(struct rq *dst_rq, struct task_struct *p)
{
	activate_task(dst_rq, p, ENQUEUE_NOCLOCK);
	wakeup_preempt(dst_rq, p, 0);
}

void attach_one_task(struct rq *dst_rq, struct task_struct *p)
{
	struct rq_flags rf;

	rq_lock(dst_rq, &rf);
	update_rq_clock(dst_rq);
	attach_task(dst_rq, p);
	rq_unlock(dst_rq, &rf);
}

/******************************************************************************
 * main function for ems                                                      *
 ******************************************************************************/
int ems_select_task_rq_rt(struct task_struct *p, int prev_cpu,
			 int sd_flag, int wake_flags)
{
	if (!(sd_flag & SD_BALANCE_FORK))
		mlt_update_task(p, MLT_STATE_NOCHANGE, sched_clock());

	return frt_select_task_rq_rt(p, prev_cpu, sd_flag, wake_flags);
}

int ems_select_task_rq_fair(struct task_struct *p, int prev_cpu,
			   int sd_flag, int wake_flag)
{
	if (!(sd_flag & SD_BALANCE_FORK))
		mlt_update_task(p, MLT_STATE_NOCHANGE, sched_clock());

	/* skip calling dynamic_fast_release_cpus from Ontime */
	if (wake_flag)
		ecs_enqueue_update(prev_cpu, p);

	return __ems_select_task_rq_fair(p, prev_cpu, sd_flag, wake_flag);
}

int ems_select_fallback_rq(struct task_struct *p, int target_cpu)
{
	if (target_cpu >= 0 && cpu_active(target_cpu))
		return target_cpu;

	return -1;
}

void ems_idle_exit(int cpu, int state)
{
	mlt_idle_exit(cpu);
}

void ems_idle_enter(int cpu, int *state)
{
	mlt_idle_enter(cpu, *state);
}

void ems_tick(struct rq *rq)
{
	/*
	 * The A14 skips all of this at the top boost level. As on the A18 it
	 * runs there too: the app start is when a CPU has to be picked well.
	 *
	 * mlt_tick should be run at first
	 */
	mlt_tick(rq);

	dslt_tick(rq);

	mhdvfs();

	halo_tick(rq);

	profile_sched_data();

	frt_update_available_cpus(rq);

	gsc_update_tick();

	ecs_update();

	monitor_sysbusy();

	somac_tasks();

	ontime_migration();

	tex_update(rq);

	lb_tick(rq);
}

void ems_enqueue_task(struct rq *rq, struct task_struct *p, int flags)
{
	bool heavy;

	mlt_enqueue_task(rq);
	heavy = profile_enqueue_task(rq, p);

	tex_enqueue_task(p, cpu_of(rq));

	freqboost_enqueue_task(p, cpu_of(rq), flags);

	dslt_enqueue_task(rq, p);

	if (ems_task_misfited(p))
		lb_enqueue_misfit_task(p, rq);

	if (heavy)
		cpufreq_update_util(rq, EGO_HEAVY_TASK);
}

void ems_dequeue_task(struct rq *rq, struct task_struct *p, int flags)
{
	mlt_dequeue_task(rq);

	profile_dequeue_task(rq, p);

	tex_dequeue_task(p, cpu_of(rq));

	freqboost_dequeue_task(p, cpu_of(rq), flags);

	dslt_dequeue_task(rq, p);

	if (ems_task_misfited(p))
		lb_dequeue_misfit_task(p, rq);
}

void ems_replace_next_task_fair(struct rq *rq, struct task_struct **p_ptr,
				struct task_struct *prev)
{
	tex_replace_next_task_fair(rq, p_ptr, prev);
}

void ems_check_preempt_wakeup(struct rq *rq, struct task_struct *p,
		bool *preempt, bool *ignore)
{
	tex_check_preempt_wakeup(rq, p, preempt, ignore);
}

void ems_do_sched_yield(struct rq *rq)
{
	struct task_struct *curr = rq->curr;

	lockdep_assert_rq_held(rq);

	tex_do_yield(curr);
}

/* If EMS allows load balancing, return 0 */
int ems_load_balance(struct rq *rq)
{
	if (sysbusy_on_somac())
		return -EBUSY;

	if (!ecs_cpu_available(rq->cpu, NULL))
		return -EBUSY;

	return 0;
}

void ems_update_misfit_status(struct task_struct *p,
			struct rq *rq, bool *need_update)
{
	lb_update_misfit_status(p, rq, need_update);
}

void ems_nohz_balancer_kick(struct rq *rq, unsigned int *flag, int *done)
{
	lb_nohz_balancer_kick(rq, flag, done);
}

void ems_can_migrate_task(struct task_struct *p, int dst_cpu, int *can_migrate)
{
	lb_can_migrate_task(p, dst_cpu, can_migrate);
}

void ems_find_busiest_queue(int dst_cpu, struct sched_group *group,
		struct cpumask *env_cpus, struct rq **busiest, int *done)
{
	lb_find_busiest_queue(dst_cpu, group, env_cpus, busiest, done);
}

extern void ems_newidle_balance(struct rq *this_rq, struct rq_flags *rf,
					int *pulled_task, int *done)
{
	lb_newidle_balance(this_rq, rf, pulled_task, done);
}

void ems_post_init_entity_util_avg(struct sched_entity *se)
{
	ntu_apply(se);
}

void ems_sched_fork_init(struct task_struct *p)
{
	tex_task_init(p);
	mlt_task_init(p);
	ems_task_misfited(p) = 0;
}

void ems_schedule(struct task_struct *prev,
		struct task_struct *next, struct rq *rq)
{
	if (prev == next)
		return;

	dslt_task_switch(rq, next);

	slack_timer_cpufreq(rq->cpu,
		get_sched_class(next) == EMS_SCHED_IDLE,
		get_sched_class(prev) == EMS_SCHED_IDLE);

	mlt_task_switch(rq->cpu, prev, next);
}

void ems_set_task_cpu(struct task_struct *p, unsigned int new_cpu)
{
	mlt_task_migration(p, new_cpu);
}

/* a boost that came with a binder call, not from user space */
#define BOOSTED_BY_BINDER	2

/*
 * From the A18: the binder thread goes first when the caller does. The caller
 * of a call with an answer hands on its own boost; a call without an answer
 * counts only between the foreground app and a real-time process.
 */
void ems_set_binder_priority(struct task_struct *p, bool oneway)
{
	/* the thread took the work by itself, the caller is not known here */
	if (p == current)
		return;

	if (oneway) {
		ems_binder_task(p) =
			(cpuctl_task_group_idx(current) == CGROUP_TOPAPP &&
			 rt_task(p->group_leader)) ||
			(cpuctl_task_group_idx(p) == CGROUP_TOPAPP &&
			 rt_task(current->group_leader));
		return;
	}

	if (is_boosted_tex_task(current)) {
		if (!ems_boosted_tex(p))
			ems_boosted_tex(p) = BOOSTED_BY_BINDER;
		return;
	}

	/* the second half is the A13's own rule */
	ems_binder_task(p) = is_important_task(current) ||
		(current->signal && current->signal->oom_score_adj == 0 &&
		 (current->prio < DEFAULT_PRIO ||
		  p->group_leader->prio < MAX_RT_PRIO));
}

void ems_restore_binder_priority(struct task_struct *p)
{
	ems_binder_task(p) = 0;
	if (ems_boosted_tex(p) == BOOSTED_BY_BINDER)
		ems_boosted_tex(p) = 0;
}

/*
 * idle load balancing details
 * - When one of the busy CPUs notice that there may be an idle rebalancing
 *   needed, they will kick the idle load balancer, which then does idle
 *   load balancing for all the idle CPUs.
 * - HK_TYPE_MISC CPUs are used for this task, because HK_TYPE_SCHED not set
 *   anywhere yet.
 * - Consider ECS cpus. If ECS seperate a cpu from scheduling, skip it.
 */
int ems_find_new_ilb(struct cpumask *nohz_idle_cpus_mask)
{
	int cpu;

	for_each_cpu_and(cpu, nohz_idle_cpus_mask,
			      housekeeping_cpumask(HK_TYPE_MISC)) {
		/* ECS doesn't allow the cpu to do idle load balance */
		if (!ecs_cpu_available(cpu, NULL))
			continue;

		if (available_idle_cpu(cpu))
			return cpu;
	}

	/* nr_cpu_ids would make the caller look for a CPU by itself */
	return -1;
}

void ems_arch_set_freq_scale(const struct cpumask *cpus, unsigned long freq,
				unsigned long max, unsigned long *scale)
{
	et_arch_set_freq_scale(cpus, freq, max, scale);
}

static ssize_t show_sched_topology(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int cpu;
	struct sched_domain *sd;
	int ret = 0;

	rcu_read_lock();
	for_each_possible_cpu(cpu) {
		int sched_domain_level = 0;

		sd = rcu_dereference_check_sched_domain(cpu_rq(cpu)->sd);
		if (!sd)
			continue;
		while (sd->parent) {
			sched_domain_level++;
			sd = sd->parent;
		}

		for (; sd; sd = sd->child) {
			ret += snprintf(buf + ret, 70,
					"[lv%d] cpu%d: flags=%#x sd->span=%#x sg->span=%#x\n",
					sched_domain_level, cpu, sd->flags,
					*(unsigned int *)cpumask_bits(sched_domain_span(sd)),
					*(unsigned int *)cpumask_bits(sched_group_span(sd->groups)));
			sched_domain_level--;
		}
		ret += snprintf(buf + ret,
				50, "----------------------------------------\n");
	}
	rcu_read_unlock();

	return ret;
}

static DEVICE_ATTR(sched_topology, S_IRUGO, show_sched_topology, NULL);

static ssize_t show_pe_list(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int index, i;
	int ret = 0;

	for (index = 0; index < num_of_list; index++) {
		struct pe_list *pl = &pe_list[index];

		ret += snprintf(buf + ret, PAGE_SIZE - ret, "pe_list[%d]: ", index);
		for (i = 0; i < pl->num_of_cpus; i++)
			ret += snprintf(buf + ret, PAGE_SIZE - ret, "<%*pbl> ",
					cpumask_pr_args(&pl->cpus[i]));
		ret += snprintf(buf + ret, PAGE_SIZE - ret, "\n");
	}

	return ret;
}

static DEVICE_ATTR(pe_list, S_IRUGO, show_pe_list, NULL);

int busy_cpu_ratio = 150;

static int ems_probe(struct platform_device *pdev)
{
	int ret;

	cpumask_speed_init();
	qjump_rq_list_init();
	pe_list_init();

	ems_kobj = &pdev->dev.kobj;

	core_init(pdev->dev.of_node);
	et_init(ems_kobj);
	mlt_init(ems_kobj, pdev->dev.of_node);
	ntu_init(ems_kobj);
	dslt_init(ems_kobj);
	profile_sched_init(ems_kobj);
	ontime_init(ems_kobj);
	cpufreq_init();
	ego_pre_init(ems_kobj);
	freqboost_init();
	frt_init(ems_kobj);
	ecs_init(ems_kobj);
	ecs_gov_stage_init(ems_kobj);
	ecs_gov_dynamic_init(ems_kobj);
	sysbusy_init(ems_kobj);
	gsc_init(ems_kobj);
	emstune_init(ems_kobj, pdev->dev.of_node, &pdev->dev);
	fv_init(ems_kobj);
	halo_governor_init(ems_kobj);
	lb_init();
	mhdvfs_init(ems_kobj);

	ret = hook_init();
	if (ret) {
		WARN_ON("EMS failed to register vendor hook\n");
		return ret;
	}

	ems_init_ioctl();

	if (sysfs_create_file(ems_kobj, &dev_attr_sched_topology.attr))
		pr_warn("failed to create sched_topology\n");

	if (sysfs_create_file(ems_kobj, &dev_attr_pe_list.attr))
		pr_warn("failed to create pe_list\n");

	if (sysfs_create_link(kernel_kobj, ems_kobj, "ems"))
		pr_warn("failed to link ems\n");

	pr_info("EMS initialized\n");

	atomic_notifier_chain_register(&panic_notifier_list, &ems_panic_nb);

	ems_init_cpufreq_notifier();

	return 0;
}

static const struct of_device_id of_ems_match[] = {
	{ .compatible = "samsung,ems", },
	{ },
};
MODULE_DEVICE_TABLE(of, of_ems_match);

static struct platform_driver ems_driver = {
	.driver = {
		.name = "ems",
		.owner = THIS_MODULE,
		.of_match_table = of_ems_match,
	},
	.probe          = ems_probe,
};

module_platform_driver(ems_driver);

MODULE_DESCRIPTION("EMS");
MODULE_LICENSE("GPL");
