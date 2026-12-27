#define pr_fmt(fmt) "qret: " fmt

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/tcp.h>
#include <linux/netdevice.h>
#include <linux/list.h>
#include <linux/spinlock.h>
#include <linux/slab.h>
#include <linux/timer.h>
#include <linux/inet.h>
#include <linux/netfilter.h>
#include <linux/netfilter_ipv4.h>
#include <linux/netfilter_ipv6.h>
#include <linux/hashtable.h>
#include <linux/hash.h>
#include <linux/atomic.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <net/tcp.h>
#include <trace/hooks/net.h>
#include <net/net_namespace.h>
#include <linux/timekeeping.h>
#include <linux/time.h>
#include <linux/jiffies.h>
#include <linux/version.h>

#define QRET_HASH_BITS 6
#define QRET_MIN_TRIGGER_DELAY_MS 100
#define QRET_FLUSH_INTERVAL HZ
#define QRET_MAX_RETRANS 6
#define QRET_MAX_LOGS 100
#define QRET_LOG_LEN 128

static char qret_log_buf[QRET_MAX_LOGS][QRET_LOG_LEN];
static int qret_log_head = 0;
static int qret_log_cnt = 0;
static DEFINE_SPINLOCK(qret_log_lock);

static atomic_t stat_triggered_cnt = ATOMIC_INIT(0);
static atomic_t stat_retrans_cnt[QRET_MAX_RETRANS]; 

struct stalled_entry {
	struct hlist_node node;
	struct sock *sk;
	int ifindex;
	unsigned long register_time;
};

static DEFINE_HASHTABLE(stalled_table, QRET_HASH_BITS);
static DEFINE_SPINLOCK(stalled_lock);
static atomic_t active_stalled_cnt = ATOMIC_INIT(0);

static unsigned long bkt_active_time[1 << QRET_HASH_BITS];

static int feature_enabled = 1;
module_param(feature_enabled, int, 0644);
MODULE_PARM_DESC(feature_enabled, "Enable Quick Retransmit (1=ON, 0=OFF)");

static unsigned int nf_hook_common(void *priv, struct sk_buff *skb, const struct nf_hook_state *state);

static struct nf_hook_ops qret_nf_ops[] = {
	{
		.hook     = (nf_hookfn *)nf_hook_common,
		.pf       = PF_INET,
		.hooknum  = NF_INET_PRE_ROUTING,
		.priority = NF_IP_PRI_FIRST,
	},
	{
		.hook     = (nf_hookfn *)nf_hook_common,
		.pf       = PF_INET6,
		.hooknum  = NF_INET_PRE_ROUTING,
		.priority = NF_IP_PRI_FIRST,
	}
};

static void qret_save_log(const char *fmt, ...)
{
	va_list args;
	unsigned long flags;
	struct timespec64 ts;
	struct tm tm;
	int offset;
	int local_offset_sec;
	char *buf;

	local_offset_sec = -(sys_tz.tz_minuteswest * 60);

	ktime_get_real_ts64(&ts);
	time64_to_tm(ts.tv_sec, local_offset_sec, &tm);

	spin_lock_irqsave(&qret_log_lock, flags);
	
	buf = qret_log_buf[qret_log_head];

	offset = snprintf(buf, QRET_LOG_LEN, 
	                  "[%04ld-%02d-%02d %02d:%02d:%02d.%06lu] ", 
	                  (long)(tm.tm_year + 1900), tm.tm_mon + 1, tm.tm_mday,
	                  tm.tm_hour, tm.tm_min, tm.tm_sec,
	                  (unsigned long)(ts.tv_nsec / 1000));

	if (offset < 0) {
		offset = 0;
	} else if (offset >= QRET_LOG_LEN) {
		offset = QRET_LOG_LEN - 1;
	}

	va_start(args, fmt);
	vsnprintf(buf + offset, QRET_LOG_LEN - offset, fmt, args);
	va_end(args);

	buf[QRET_LOG_LEN - 1] = '\0';

	qret_log_head = (qret_log_head + 1) % QRET_MAX_LOGS;
	if (qret_log_cnt < QRET_MAX_LOGS)
		qret_log_cnt++;

	spin_unlock_irqrestore(&qret_log_lock, flags);
}

static int qret_stats_show(struct seq_file *m, void *v)
{
	int i;

	seq_printf(m, "Triggered: %d\n", atomic_read(&stat_triggered_cnt));
	
	seq_printf(m, "--- Retransmit Stats ---\n");
	for (i = 0; i < QRET_MAX_RETRANS - 1; i++) {
		seq_printf(m, "RET %d: %d\n", i, atomic_read(&stat_retrans_cnt[i]));
	}
	seq_printf(m, "RET 5+: %d\n", atomic_read(&stat_retrans_cnt[QRET_MAX_RETRANS - 1]));

	return 0;
}

static int qret_logs_show(struct seq_file *m, void *v)
{
	unsigned long flags;
	int i, idx;

	seq_printf(m, "--- QRET Internal Ring Buffer (Last %d events) ---\n", qret_log_cnt);
	
	spin_lock_irqsave(&qret_log_lock, flags);
	for (i = 0; i < qret_log_cnt; i++) {
		idx = (qret_log_head - qret_log_cnt + i + QRET_MAX_LOGS) % QRET_MAX_LOGS;
		seq_printf(m, "%s", qret_log_buf[idx]);
	}
	spin_unlock_irqrestore(&qret_log_lock, flags);
	
	return 0;
}

static bool is_meaningful_packet_v4(struct sk_buff *skb)
{
	struct iphdr *iph = ip_hdr(skb);
	if (ipv4_is_multicast(iph->daddr) || iph->daddr == htonl(INADDR_BROADCAST) ||
	    ipv4_is_loopback(iph->daddr) || ipv4_is_zeronet(iph->daddr) || 
	    ipv4_is_linklocal_169(iph->daddr))
		return false;
	return true;
}

static bool is_meaningful_packet_v6(struct sk_buff *skb)
{
	struct ipv6hdr *ip6h;
	if (!pskb_may_pull(skb, sizeof(struct ipv6hdr)))
		return false;
	ip6h = ipv6_hdr(skb);
	if (ipv6_addr_is_multicast(&ip6h->daddr) || ipv6_addr_loopback(&ip6h->daddr) ||
	    (ipv6_addr_type(&ip6h->daddr) & IPV6_ADDR_LINKLOCAL))
		return false;
	return true;
}

static inline u32 get_bucket_index(int ifindex)
{
	return hash_32(ifindex, QRET_HASH_BITS);
}

static void common_rx_handler(struct net_device *incoming_dev)
{
	struct stalled_entry *entry;
	struct hlist_node *tmp;
	struct hlist_head process_list;
	int key;
	u32 bkt_idx;
	unsigned long flags;
	unsigned long now = jiffies;
	unsigned long last_active;
	bool is_recent_rx;
	bool is_recent_retrans;

	if (!incoming_dev)
		return;

	key = incoming_dev->ifindex;
	bkt_idx = get_bucket_index(key);

	last_active = bkt_active_time[bkt_idx];
	bkt_active_time[bkt_idx] = now;

	if (hlist_empty(&stalled_table[bkt_idx]))
		return;

	is_recent_rx = time_before(now, last_active + QRET_FLUSH_INTERVAL);

	INIT_HLIST_HEAD(&process_list);

	spin_lock_irqsave(&stalled_lock, flags);
	hash_for_each_possible_safe(stalled_table, entry, tmp, node, key) {
		if (entry && entry->ifindex == key) {
			hash_del(&entry->node);
			atomic_dec(&active_stalled_cnt);

			is_recent_retrans = time_before(now, entry->register_time + msecs_to_jiffies(QRET_MIN_TRIGGER_DELAY_MS));

			if (is_recent_rx || is_recent_retrans) {
				sock_put(entry->sk);
				kfree(entry);
			} else {
				hlist_add_head(&entry->node, &process_list);
			}
		}
	}
	spin_unlock_irqrestore(&stalled_lock, flags);

	hlist_for_each_entry_safe(entry, tmp, &process_list, node) {
		struct sock *sk = entry->sk;
		struct inet_connection_sock *icsk = inet_csk(sk);

		bh_lock_sock(sk);

		if (!sock_owned_by_user(sk) && sk->sk_state != TCP_CLOSE) {
			if (icsk->icsk_pending == ICSK_TIME_RETRANS && timer_pending(&icsk->icsk_retransmit_timer)) {
				if (!feature_enabled) {
					qret_save_log("SHADOW_WAKEUP sk=%p | BO:%d\n", sk, icsk->icsk_backoff);
				} else {
					if (icsk->icsk_backoff > 0)
						icsk->icsk_backoff--;

					/*
					 * icsk_timeout was removed in v6.15
					 * (commit a7c428ee8f59 "tcp/dccp: remove
					 * icsk->icsk_timeout"); its value now lives in
					 * icsk_retransmit_timer.expires, which the
					 * sk_reset_timer() below updates.
					 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 15, 0)
					icsk->icsk_timeout = jiffies;
#endif
					sk_reset_timer(sk, &icsk->icsk_retransmit_timer, jiffies);

					atomic_inc(&stat_triggered_cnt);

					qret_save_log("WAKEUP sk=%p | BO:%d\n", sk, icsk->icsk_backoff);
				}
			}
		}

		bh_unlock_sock(sk);
		sock_put(sk);
		kfree(entry);
	}
}

static void vh_tcp_state_change(void *data, struct sock *sk, enum tcp_state_change_reason reason, int state)
{
	struct stalled_entry *entry;
	struct hlist_node *tmp;
	struct net_device *dev;
	struct inet_connection_sock *icsk;
	unsigned long flags;
	int bkt;
	bool found = false;

	if (!sk)
		return;

	if (state == TCP_CLOSE) {
		if (atomic_read(&active_stalled_cnt) == 0)
			return;

		spin_lock_irqsave(&stalled_lock, flags);
		hash_for_each_safe(stalled_table, bkt, tmp, entry, node) {
			if (entry->sk == sk) {
				hash_del(&entry->node);
				atomic_dec(&active_stalled_cnt);
				found = true;
				break;
			}
		}
		spin_unlock_irqrestore(&stalled_lock, flags);

		if (found) {	
			qret_save_log("UNREGISTER (Closed) sk=%p\n", sk); 
			sock_put(sk);
			kfree(entry);
		}
	}
	else if (reason == TCP_STATE_CHANGE_REASON_RETRANSMIT) {
		icsk = inet_csk(sk);

		if (state == TCP_SYN_SENT || state == TCP_SYN_RECV)
			return;

		if (icsk->icsk_retransmits < QRET_MAX_RETRANS - 1)
			atomic_inc(&stat_retrans_cnt[icsk->icsk_retransmits]);
		else
			atomic_inc(&stat_retrans_cnt[QRET_MAX_RETRANS - 1]);

		dev = (sk->sk_dst_cache) ? sk->sk_dst_cache->dev : NULL;

		/* Target only wlan interfaces */
		if (!dev || dev->name[0] != 'w' || dev->name[1] != 'l')
			return;

		if (icsk->icsk_retransmits == 1) {
			u32 bkt_idx = get_bucket_index(dev->ifindex);

			entry = kmalloc(sizeof(*entry), GFP_ATOMIC);
			if (!entry)
				return;

			sock_hold(sk);
			entry->sk = sk;
			entry->ifindex = dev->ifindex;
			entry->register_time = jiffies;

			spin_lock_irqsave(&stalled_lock, flags);
			if (hlist_empty(&stalled_table[bkt_idx])) {
				bkt_active_time[bkt_idx] = jiffies;
			}
			hash_add(stalled_table, &entry->node, entry->ifindex);
			spin_unlock_irqrestore(&stalled_lock, flags);

			atomic_inc(&active_stalled_cnt);

			qret_save_log("REGISTER Stalled on %s (idx=%d) sk=%p | RET:%d\n", 
			 	dev->name, entry->ifindex, sk, icsk->icsk_retransmits);
		} else if (icsk->icsk_retransmits > 1) {
			spin_lock_irqsave(&stalled_lock, flags);
			hash_for_each_possible(stalled_table, entry, node, dev->ifindex) {
				if (entry->sk == sk) {
					entry->register_time = jiffies;
					break;
				}
			}
			spin_unlock_irqrestore(&stalled_lock, flags);
		}
	}
}

static unsigned int nf_hook_common(void *priv, struct sk_buff *skb, const struct nf_hook_state *state)
{
	u32 bkt_idx;

	if (atomic_read(&active_stalled_cnt) == 0 || !skb || !state->in)
		return NF_ACCEPT;

	bkt_idx = get_bucket_index(state->in->ifindex);
	if (hlist_empty(&stalled_table[bkt_idx]))
		return NF_ACCEPT;

	if (state->pf == PF_INET && !is_meaningful_packet_v4(skb))
		return NF_ACCEPT;
	else if (state->pf == PF_INET6 && !is_meaningful_packet_v6(skb))
		return NF_ACCEPT;
	else if (state->pf != PF_INET && state->pf != PF_INET6)
		return NF_ACCEPT;

	common_rx_handler(state->in);

	return NF_ACCEPT;
}

static int __init qret_init(void)
{
	int ret;

	hash_init(stalled_table);
	memset(bkt_active_time, 0, sizeof(bkt_active_time));

	ret = register_trace_android_vh_tcp_state_change(vh_tcp_state_change, NULL);
	if (ret)
		return ret;

	ret = nf_register_net_hooks(&init_net, qret_nf_ops, ARRAY_SIZE(qret_nf_ops));
	if (ret) {
		unregister_trace_android_vh_tcp_state_change(vh_tcp_state_change, NULL);
		return ret;
	}

	proc_create_single("qret_stats", 0444, init_net.proc_net, qret_stats_show);
	proc_create_single("qret_logs", 0444, init_net.proc_net, qret_logs_show);
	pr_info("init success\n");
	return 0;
}

static void __exit qret_exit(void)
{
	struct stalled_entry *entry;
	struct hlist_node *tmp;
	int bkt;

	remove_proc_entry("qret_stats", init_net.proc_net);
	remove_proc_entry("qret_logs", init_net.proc_net);

	unregister_trace_android_vh_tcp_state_change(vh_tcp_state_change, NULL);
	nf_unregister_net_hooks(&init_net, qret_nf_ops, ARRAY_SIZE(qret_nf_ops));

	hash_for_each_safe(stalled_table, bkt, tmp, entry, node) {
		hash_del(&entry->node);
		sock_put(entry->sk);
		kfree(entry);
	}

	pr_info("exit success\n");
}

module_init(qret_init);
module_exit(qret_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Samsung Electronics");
MODULE_DESCRIPTION("Quick Retransmit Module");
