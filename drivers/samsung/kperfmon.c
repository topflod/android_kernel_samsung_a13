// SPDX-License-Identifier: GPL-2.0
// SPDX-FileCopyrightText: The LineageOS Project
/*
 * /proc/kperfmon, the performance log of One UI ("OLOG" in a bug report).
 *
 * perfmond and the framework write one record per event: app starts, slow main
 * loops, lock contention, memory pressure. Reading gives them as text. The file
 * and the record format are the ones of the Galaxy A18 (SM-A185F) kernel, the
 * code is written for the A13: a byte ring and a seq_file instead of a packet
 * per read() with global position.
 */
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/uidgid.h>
#include <linux/vmalloc.h>

#define KPERFMON_TEXT_MAX	(256 - 24)

struct kperfmon_record {
	u8	month;
	u8	day;
	u8	hour;
	u8	minute;
	u8	second;
	__le16	msecond;
	__le16	pid;
	__le16	tid;
	u8	type;
	u8	id;
	u8	pname[10];
	u8	len;
	char	text[KPERFMON_TEXT_MAX];
} __packed;

#define KPERFMON_HEADER		offsetof(struct kperfmon_record, text)

/* first byte of a write */
enum { KPERFMON_WRITE_RECORD, KPERFMON_WRITE_COMMAND };

static const char * const kperfmon_types[] = { "DEF", "LOG", "EVT", "WRN", "CRI" };

static const char * const kperfmon_ids[] = {
	"UNKNOWN", " ", "LCDV", "ARGOS", "APPLAUNCH", "LOADAPK", "MAINLOOPER",
	"EXCESSIVECPUUSAGE", "ACTIVITYSLOW", "BROADCAST", "STORE", "CPUTOP", "LCD",
	"CPU", "LOCKCONTENTION", "CPUFREQ", "MEMPRESSURE", "INPUTD", "AMPSS",
	"SERVICEMANAGERSLOW", "IPCSTARVE", "SCREENSHOT", "MUTEX", "SYSTEMSERVER",
	"PERFETTOLOGGINGENABLED", "BIGDATA", "PSI", "JANK",
};

/* version lines of the programs that write here, shown first */
static const char * const kperfmon_commands[] = {
	"java_version", "nativelib_version", "perfmond_version",
};
static char kperfmon_versions[ARRAY_SIZE(kperfmon_commands)][96];

static DEFINE_MUTEX(kperfmon_lock);
static u8 *kperfmon_ring;
static u32 kperfmon_size;		/* power of two */
static u64 kperfmon_tail, kperfmon_head;	/* bytes since boot */

static void kperfmon_get(u64 pos, void *to, u32 len)
{
	u32 off = pos & (kperfmon_size - 1);
	u32 first = min(len, kperfmon_size - off);

	memcpy(to, kperfmon_ring + off, first);
	memcpy(to + first, kperfmon_ring, len - first);
}

static void kperfmon_put(u64 pos, const void *from, u32 len)
{
	u32 off = pos & (kperfmon_size - 1);
	u32 first = min(len, kperfmon_size - off);

	memcpy(kperfmon_ring + off, from, first);
	memcpy(kperfmon_ring, from + first, len - first);
}

static u32 kperfmon_record_len(u64 pos)
{
	u8 len;

	kperfmon_get(pos + offsetof(struct kperfmon_record, len), &len, 1);
	return KPERFMON_HEADER + len;
}

static void kperfmon_add(struct kperfmon_record *rec, size_t len)
{
	u32 size;

	if (len < KPERFMON_HEADER)
		return;

	rec->len = min_t(size_t, rec->len, len - KPERFMON_HEADER);
	size = KPERFMON_HEADER + rec->len;

	mutex_lock(&kperfmon_lock);
	while (kperfmon_head + size - kperfmon_tail > kperfmon_size)
		kperfmon_tail += kperfmon_record_len(kperfmon_tail);
	kperfmon_put(kperfmon_head, rec, size);
	kperfmon_head += size;
	mutex_unlock(&kperfmon_lock);
}

static void kperfmon_command(const char *cmd)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(kperfmon_commands); i++) {
		if (!str_has_prefix(cmd, kperfmon_commands[i]))
			continue;

		mutex_lock(&kperfmon_lock);
		strscpy(kperfmon_versions[i], cmd, sizeof(kperfmon_versions[i]));
		mutex_unlock(&kperfmon_lock);
		return;
	}
}

static ssize_t kperfmon_write(struct file *file, const char __user *data,
			      size_t length, loff_t *pos)
{
	struct {
		u8 what;
		union {
			struct kperfmon_record rec;
			char cmd[sizeof(struct kperfmon_record)];
		};
		u8 end;
	} __packed buf;
	size_t len = min(length, offsetof(typeof(buf), end));

	if (!len)
		return 0;

	memset(&buf, 0, sizeof(buf));
	if (copy_from_user(&buf, data, len))
		return -EFAULT;

	/* the writers send the number or the digit */
	if (buf.what >= '0')
		buf.what -= '0';

	if (buf.what == KPERFMON_WRITE_RECORD)
		kperfmon_add(&buf.rec, len - 1);
	else if (buf.what == KPERFMON_WRITE_COMMAND)
		kperfmon_command(buf.cmd);

	return length;
}

/* *pos: 0 is the head line, then byte position of a record + 1 */
static void *kperfmon_seq_at(loff_t *pos)
{
	u64 at = max_t(u64, *pos - 1, kperfmon_tail);

	if (at >= kperfmon_head)
		return NULL;

	*pos = at + 1;
	return pos;
}

static void *kperfmon_seq_start(struct seq_file *m, loff_t *pos)
{
	mutex_lock(&kperfmon_lock);
	return *pos ? kperfmon_seq_at(pos) : SEQ_START_TOKEN;
}

static void *kperfmon_seq_next(struct seq_file *m, void *v, loff_t *pos)
{
	if (v == SEQ_START_TOKEN)
		*pos = 1;
	else
		*pos += kperfmon_record_len(*pos - 1);

	return kperfmon_seq_at(pos);
}

static void kperfmon_seq_stop(struct seq_file *m, void *v)
{
	mutex_unlock(&kperfmon_lock);
}

static int kperfmon_seq_show(struct seq_file *m, void *v)
{
	struct kperfmon_record rec;
	u64 at;
	int i;

	if (v == SEQ_START_TOKEN) {
		seq_printf(m, "kperfmon buffer size [%uM]\n", kperfmon_size / SZ_1M);
		for (i = 0; i < ARRAY_SIZE(kperfmon_versions); i++)
			if (kperfmon_versions[i][0])
				seq_printf(m, "%s\n", kperfmon_versions[i]);
		return 0;
	}

	at = *(loff_t *)v - 1;
	kperfmon_get(at, &rec, min_t(u32, kperfmon_record_len(at), sizeof(rec)));
	rec.len = min_t(u8, rec.len, KPERFMON_TEXT_MAX);

	if (rec.type >= ARRAY_SIZE(kperfmon_types))
		rec.type = 1;
	if (rec.id >= ARRAY_SIZE(kperfmon_ids))
		rec.id = 0;

	seq_printf(m, "[%02d-%02d %02d:%02d:%02d.%03d %d %5d %5d (%3d)][%s][%s] %.*s\n",
		   rec.month, rec.day, rec.hour, rec.minute, rec.second,
		   le16_to_cpu(rec.msecond), rec.type, le16_to_cpu(rec.pid),
		   le16_to_cpu(rec.tid), rec.len, kperfmon_types[rec.type],
		   kperfmon_ids[rec.id], rec.len, rec.text);
	return 0;
}

static const struct seq_operations kperfmon_seq_ops = {
	.start	= kperfmon_seq_start,
	.next	= kperfmon_seq_next,
	.stop	= kperfmon_seq_stop,
	.show	= kperfmon_seq_show,
};

static int kperfmon_open(struct inode *inode, struct file *file)
{
	return seq_open(file, &kperfmon_seq_ops);
}

static const struct proc_ops kperfmon_proc_ops = {
	.proc_open	= kperfmon_open,
	.proc_read	= seq_read,
	.proc_write	= kperfmon_write,
	.proc_lseek	= seq_lseek,
	.proc_release	= seq_release,
};

static int __init kperfmon_init(void)
{
	struct proc_dir_entry *entry;

	/* The A18 takes 2 MB up to 4 GB of RAM, else 5 MB */
	kperfmon_size = SZ_2M;
	kperfmon_ring = vzalloc(kperfmon_size);
	if (!kperfmon_ring)
		return -ENOMEM;

	entry = proc_create("kperfmon", 0660, NULL, &kperfmon_proc_ops);
	if (!entry) {
		vfree(kperfmon_ring);
		return -ENOMEM;
	}

	/* shell reads it for the bug report, the group is root as on the A18 */
	proc_set_user(entry, KUIDT_INIT(2000), GLOBAL_ROOT_GID);
	return 0;
}
module_init(kperfmon_init);
