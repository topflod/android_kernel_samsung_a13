// SPDX-License-Identifier: GPL-2.0-only
// SPDX-FileCopyrightText: The LineageOS Project
/*
 * /proc/resume_profile: what took longer than 1 ms at the last wakeup from
 * sleep. Idea and file name from the Galaxy A18 (sec_debug_resume_profile.c),
 * written for the A13: a fixed table instead of lists that are allocated while
 * the devices are still off.
 */
#include <linux/device.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/sched.h>
#include <linux/sched/clock.h>
#include <linux/seq_file.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <trace/events/power.h>

#define RESPRF_ENTRIES	128
#define RESPRF_SLOW_NS	NSEC_PER_MSEC

struct resprf_entry {
	char	name[32];	/* stage or driver */
	char	dev[32];	/* empty for a stage */
	char	ops[24];
	u64	start;
	u64	time;		/* 0: a stage that has only begun */
};

static struct resprf_entry resprf_table[RESPRF_ENTRIES];
static DEFINE_RAW_SPINLOCK(resprf_lock);
static unsigned int resprf_nr;
static struct task_struct *resprf_task;	/* set while the phone wakes up */
static struct device *resprf_dev;
static const char *resprf_ops;
static u64 resprf_start;

static void resprf_add(const char *name, const char *dev, const char *ops, u64 start, u64 time)
{
	struct resprf_entry *e;
	unsigned long flags;

	raw_spin_lock_irqsave(&resprf_lock, flags);
	if (resprf_nr < RESPRF_ENTRIES) {
		e = &resprf_table[resprf_nr++];
		strscpy(e->name, name, sizeof(e->name));
		strscpy(e->dev, dev, sizeof(e->dev));
		strscpy(e->ops, ops, sizeof(e->ops));
		e->start = start;
		e->time = time;
	}
	raw_spin_unlock_irqrestore(&resprf_lock, flags);
}

static void resprf_suspend_resume(void *data, const char *action, int val, bool start)
{
	if (!start && !strcmp(action, "machine_suspend")) {
		WRITE_ONCE(resprf_nr, 0);
		resprf_dev = NULL;
		WRITE_ONCE(resprf_task, current);
	}

	if (READ_ONCE(resprf_task) != current)
		return;

	resprf_add(action, "", start ? "begins" : "done", local_clock(), 0);

	if (!start && !strcmp(action, "thaw_processes"))
		WRITE_ONCE(resprf_task, NULL);
}

/* Only the callbacks that run in the thread that wakes the phone up hold it up */
static void resprf_callback_start(void *data, struct device *dev, const char *pm_ops, int event)
{
	if (READ_ONCE(resprf_task) != current)
		return;

	resprf_dev = dev;
	resprf_ops = pm_ops;
	resprf_start = local_clock();
}

static void resprf_callback_end(void *data, struct device *dev, int error)
{
	u64 time;

	if (READ_ONCE(resprf_task) != current || resprf_dev != dev)
		return;

	time = local_clock() - resprf_start;
	resprf_dev = NULL;
	if (time >= RESPRF_SLOW_NS)
		resprf_add(dev_driver_string(dev), dev_name(dev), resprf_ops ?: "", resprf_start, time);
}

static int resprf_show(struct seq_file *m, void *v)
{
	struct resprf_entry e;
	unsigned int i;
	u64 us;

	for (i = 0; ; i++) {
		raw_spin_lock_irq(&resprf_lock);
		if (i >= resprf_nr) {
			raw_spin_unlock_irq(&resprf_lock);
			break;
		}
		e = resprf_table[i];
		raw_spin_unlock_irq(&resprf_lock);

		us = div_u64(e.start, NSEC_PER_USEC);
		if (!e.dev[0])
			seq_printf(m, "%6llu.%06llu %s %s\n", us / USEC_PER_SEC, us % USEC_PER_SEC,
				   e.name, e.ops);
		else
			seq_printf(m, "%6llu.%06llu   %s %s (%s): %llu us\n", us / USEC_PER_SEC,
				   us % USEC_PER_SEC, e.name, e.dev, strim(e.ops),
				   div_u64(e.time, NSEC_PER_USEC));
	}

	return 0;
}

static int __init resprf_init(void)
{
	if (!proc_create_single("resume_profile", 0440, NULL, resprf_show))
		return -ENOMEM;

	register_trace_suspend_resume(resprf_suspend_resume, NULL);
	register_trace_device_pm_callback_start(resprf_callback_start, NULL);
	register_trace_device_pm_callback_end(resprf_callback_end, NULL);
	return 0;
}
late_initcall_sync(resprf_init);
