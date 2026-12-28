// SPDX-License-Identifier: GPL-2.0-only
// SPDX-FileCopyrightText: The LineageOS Project
/*
 * Keep the last kernel warnings (WARN, KFENCE) with their call stack and print
 * them again when the kernel crashes: often the first warning is the cause, and
 * by then it has left the log. On an oops also name the slab objects that the
 * registers point to. Idea from the Galaxy A18 (sec_debug_kerror_report.c and
 * sec_debug_slab_info.c), written for the A13.
 */
#include <linux/kdebug.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/mm.h>
#include <linux/panic_notifier.h>
#include <linux/sched.h>
#include <linux/sched/clock.h>
#include <linux/stacktrace.h>
#include <trace/events/error_report.h>

#define KERROR_RECORDS	8	/* power of two */
#define KERROR_STACK	32

struct kerror_record {
	u64 time;
	unsigned long where;
	unsigned long stack[KERROR_STACK];
	unsigned int nr_stack;
	int detector;
	int cpu;
	int pid;
};

static struct kerror_record kerror_records[KERROR_RECORDS];
static atomic_t kerror_count;

static const char *kerror_name(int detector)
{
	switch (detector) {
	case ERROR_DETECTOR_KFENCE:
		return "KFENCE";
	case ERROR_DETECTOR_KASAN:
		return "KASAN";
	case ERROR_DETECTOR_WARN:
		return "WARN";
	default:
		return "other";
	}
}

static void kerror_report_end(void *data, enum error_detector detector, unsigned long id)
{
	unsigned int nr = atomic_fetch_inc(&kerror_count);
	struct kerror_record *rec = &kerror_records[nr & (KERROR_RECORDS - 1)];

	rec->time = local_clock();
	rec->where = id;
	rec->detector = detector;
	rec->cpu = raw_smp_processor_id();
	rec->pid = task_pid_nr(current);
	rec->nr_stack = stack_trace_save(rec->stack, KERROR_STACK, 2);
}

static int kerror_panic(struct notifier_block *nb, unsigned long action, void *data)
{
	unsigned int count = atomic_read(&kerror_count);
	unsigned int nr = count > KERROR_RECORDS ? count - KERROR_RECORDS : 0;

	if (count)
		pr_info("sec_debug: %u warnings before this crash\n", count);

	for (; nr < count; nr++) {
		struct kerror_record *rec = &kerror_records[nr & (KERROR_RECORDS - 1)];
		u64 us = div_u64(rec->time, NSEC_PER_USEC);

		pr_info("%s #%u at %llu.%06llu cpu %d pid %d: %pS\n", kerror_name(rec->detector), nr,
			us / USEC_PER_SEC, us % USEC_PER_SEC, rec->cpu, rec->pid,
			(void *)rec->where);
		stack_trace_print(rec->stack, rec->nr_stack, 1);
	}

	return NOTIFY_DONE;
}

static struct notifier_block kerror_panic_nb = {
	.notifier_call = kerror_panic,
};

static int kerror_die(struct notifier_block *nb, unsigned long action, void *data)
{
	struct die_args *args = data;
	unsigned long reg;
	int i;

	if (action != DIE_OOPS || !args->regs || user_mode(args->regs))
		return NOTIFY_DONE;

	for (i = 0; i < 31; i++) {
		reg = args->regs->regs[i];
		if (!virt_addr_valid((void *)reg) || !PageSlab(virt_to_page((void *)reg)))
			continue;
		pr_info("x%d %px", i, (void *)reg);
		mem_dump_obj((void *)reg);
	}

	return NOTIFY_DONE;
}

static struct notifier_block kerror_die_nb = {
	.notifier_call = kerror_die,
};

static int __init kerror_init(void)
{
	register_trace_error_report_end(kerror_report_end, NULL);
	atomic_notifier_chain_register(&panic_notifier_list, &kerror_panic_nb);
	register_die_notifier(&kerror_die_nb);
	return 0;
}
late_initcall(kerror_init);
