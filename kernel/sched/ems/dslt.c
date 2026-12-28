// SPDX-License-Identifier: GPL-2.0
// SPDX-FileCopyrightText: The LineageOS Project
/*
 * Load weight per group
 *
 * The EMS of the Galaxy A18 (6.12) can count the time a task runs and the time
 * it only waits for a CPU with a different weight per cgroup ("DSLT"), e.g.
 * 20 % of the waiting time of the foreground app raises the clock, and the work
 * of background apps counts 10 % less. The A18 keeps a second load average for
 * every task and every runqueue for this, next to the one of the scheduler.
 *
 * This is the same idea on top of the average that is there already. The load
 * average is linear: util_avg is the time a task was running, runnable_avg the
 * time it was running or waiting, so for a task
 *
 *	load = running * util_avg + waiting * (runnable_avg - util_avg)
 *
 * is what a second average would show. For a runqueue only the difference to
 * its util_avg is tracked, with the half-life of the scheduler's average.
 */
#include "../sched.h"
#include "../pelt.h"
#include "ems.h"

#define DSLT_RUNNING_DEFAULT	100
#define DSLT_WAITING_DEFAULT	0

/* 2^25 ns = 33.5 ms, PELT has 32.8 ms */
#define DSLT_HALF_LIFE_SHIFT	25
#define DSLT_ONE		(1 << 20)

static int dslt_running[CGROUP_COUNT];
static int dslt_waiting[CGROUP_COUNT];
static int dslt_util_est[CGROUP_COUNT];
static bool dslt_weighted;

/* all fields are written with the lock of the runqueue held */
struct dslt_rq {
	u64	stamp;
	s64	extra;		/* capacity << SCHED_CAPACITY_SHIFT */
	int	waiting;	/* sum of the queued tasks, percent */
	int	curr;		/* correction for the task that runs, percent */
	long	util_est;	/* sum of the queued tasks */
};
static DEFINE_PER_CPU(struct dslt_rq, dslt_rqs);

/* 2^-(delta / half-life), DSLT_ONE = nothing decayed */
static u64 dslt_decay(u64 delta)
{
	u64 periods = delta >> DSLT_HALF_LIFE_SHIFT;
	u64 x, f;

	if (periods > 20)
		return 0;

	/* 1 - 0.693x + 0.193x^2, exact at both ends, 0 <= x < 1 */
	x = (delta & ((1ULL << DSLT_HALF_LIFE_SHIFT) - 1)) >> 5;
	f = DSLT_ONE - ((710 * x) >> 10) + ((198 * ((x * x) >> 20)) >> 10);

	return f >> periods;
}

static void dslt_update_rq(struct rq *rq)
{
	int cpu = cpu_of(rq);
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu);
	u64 now = sched_clock(), decay;
	s64 percent = d->waiting + d->curr, target = 0;

	if (!d->extra && !percent) {
		WRITE_ONCE(d->stamp, now);
		return;
	}

	if ((s64)(now - d->stamp) <= 0)
		return;

	/* time on a slow CPU counts less, as in the scheduler's average */
	if (percent)
		target = div_s64(percent * arch_scale_cpu_capacity(cpu) *
				 arch_scale_freq_capacity(cpu), 100);

	decay = dslt_decay(now - d->stamp);
	WRITE_ONCE(d->extra, (d->extra * (s64)decay +
			      target * (s64)(DSLT_ONE - decay)) >> 20);
	WRITE_ONCE(d->stamp, now);
}

/* load of a CPU, from its util_avg */
unsigned long dslt_cpu_util(int cpu, unsigned long util)
{
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu);
	s64 extra = READ_ONCE(d->extra), delta;

	if (!extra)
		return util;

	delta = sched_clock() - READ_ONCE(d->stamp);
	if (delta > 0)
		extra = (extra * (s64)dslt_decay(delta)) >> 20;

	return max_t(s64, (s64)util + (extra >> SCHED_CAPACITY_SHIFT), 0);
}

unsigned long dslt_cpu_util_est(int cpu)
{
	return max(READ_ONCE(per_cpu_ptr(&dslt_rqs, cpu)->util_est), 0L);
}

unsigned long dslt_task_util(struct task_struct *p)
{
	unsigned long util = READ_ONCE(p->se.avg.util_avg), runnable;
	int grp;

	if (!READ_ONCE(dslt_weighted))
		return util;

	grp = cpuctl_task_group_idx(p);
	runnable = READ_ONCE(p->se.avg.runnable_avg);
	runnable = runnable > util ? runnable - util : 0;

	util = (util * READ_ONCE(dslt_running[grp]) +
		runnable * READ_ONCE(dslt_waiting[grp])) / 100;

	return min_t(unsigned long, util, SCHED_CAPACITY_SCALE);
}

/* the load a task had when it last went to sleep, only for some groups */
unsigned long dslt_task_util_est(struct task_struct *p)
{
	int grp = cpuctl_task_group_idx(p);

	if (!READ_ONCE(dslt_util_est[grp]))
		return 0;

	return (READ_ONCE(p->se.avg.util_est) & ~UTIL_AVG_UNCHANGED) *
		READ_ONCE(dslt_running[grp]) / 100;
}

void dslt_enqueue_task(struct rq *rq, struct task_struct *p)
{
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu_of(rq));

	if (get_sched_class(p) != EMS_SCHED_FAIR) {
		ems_dslt_waiting(p) = 0;
		ems_dslt_util_est(p) = 0;
		return;
	}

	dslt_update_rq(rq);

	/* what is added here is taken away again, whatever the settings are then */
	ems_dslt_waiting(p) = READ_ONCE(dslt_waiting[cpuctl_task_group_idx(p)]);
	ems_dslt_util_est(p) = dslt_task_util_est(p);

	d->waiting += (int)ems_dslt_waiting(p);
	WRITE_ONCE(d->util_est, d->util_est + (long)ems_dslt_util_est(p));
}

void dslt_dequeue_task(struct rq *rq, struct task_struct *p)
{
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu_of(rq));

	dslt_update_rq(rq);

	d->waiting -= (int)ems_dslt_waiting(p);
	WRITE_ONCE(d->util_est, d->util_est - (long)ems_dslt_util_est(p));

	ems_dslt_waiting(p) = 0;
	ems_dslt_util_est(p) = 0;
}

void dslt_task_switch(struct rq *rq, struct task_struct *next)
{
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu_of(rq));
	int curr = 0;

	if (get_sched_class(next) == EMS_SCHED_FAIR && READ_ONCE(dslt_weighted))
		curr = READ_ONCE(dslt_running[cpuctl_task_group_idx(next)]) -
			100 - (int)ems_dslt_waiting(next);

	if (!curr && !d->curr && !d->extra)
		return;

	dslt_update_rq(rq);
	d->curr = curr;
}

void dslt_tick(struct rq *rq)
{
	struct dslt_rq *d = per_cpu_ptr(&dslt_rqs, cpu_of(rq));
	unsigned long flags;

	if (!READ_ONCE(dslt_weighted) && !READ_ONCE(d->extra))
		return;

	raw_spin_rq_lock_irqsave(rq, flags);
	dslt_update_rq(rq);
	raw_spin_rq_unlock_irqrestore(rq, flags);
}

static int dslt_emstune_notifier_call(struct notifier_block *nb,
				      unsigned long val, void *v)
{
	struct emstune_set *cur_set = (struct emstune_set *)v;
	bool weighted = false;
	int i;

	for (i = 0; i < CGROUP_COUNT; i++) {
		WRITE_ONCE(dslt_running[i], cur_set->dslt.running[i]);
		WRITE_ONCE(dslt_waiting[i], cur_set->dslt.waiting[i]);
		WRITE_ONCE(dslt_util_est[i], cur_set->util_est.enabled[i]);

		if (cur_set->dslt.running[i] != DSLT_RUNNING_DEFAULT ||
		    cur_set->dslt.waiting[i] != DSLT_WAITING_DEFAULT)
			weighted = true;
	}
	WRITE_ONCE(dslt_weighted, weighted);

	return NOTIFY_OK;
}

static struct notifier_block dslt_emstune_notifier = {
	.notifier_call = dslt_emstune_notifier_call,
};

static ssize_t show_dslt(struct kobject *kobj, struct kobj_attribute *attr,
			 char *buf)
{
	int i, cpu, ret = 0;

	for (i = 0; i < CGROUP_COUNT; i++)
		ret += sysfs_emit_at(buf, ret, "%-18s running=%d waiting=%d util_est=%d\n",
				     task_cgroup_name[i], dslt_running[i],
				     dslt_waiting[i], dslt_util_est[i]);

	for_each_possible_cpu(cpu)
		ret += sysfs_emit_at(buf, ret, "cpu%d util=%lu weighted=%lu util_est=%lu\n",
				     cpu, READ_ONCE(cpu_rq(cpu)->cfs.avg.util_avg),
				     dslt_cpu_util(cpu, READ_ONCE(cpu_rq(cpu)->cfs.avg.util_avg)),
				     dslt_cpu_util_est(cpu));

	return ret;
}

static struct kobj_attribute dslt_attr = __ATTR(dslt, 0444, show_dslt, NULL);

void dslt_init(struct kobject *ems_kobj)
{
	int i;

	for (i = 0; i < CGROUP_COUNT; i++) {
		dslt_running[i] = DSLT_RUNNING_DEFAULT;
		dslt_waiting[i] = DSLT_WAITING_DEFAULT;
		dslt_util_est[i] = 1;
	}

	emstune_register_notifier(&dslt_emstune_notifier);

	if (sysfs_create_file(ems_kobj, &dslt_attr.attr))
		pr_warn("%s: failed to create sysfs node\n", __func__);
}
