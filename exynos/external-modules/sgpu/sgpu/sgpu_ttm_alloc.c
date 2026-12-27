// SPDX-License-Identifier: GPL-2.0

#include <uapi/linux/sched/types.h>

#include <linux/kernel.h>
#include <linux/debugfs.h>
#include <linux/atomic.h>
#include <drm/ttm/ttm_tt.h>
#include <drm/ttm/ttm_bo.h>

#include "amdgpu.h"
#include "amdgpu_trace.h"
#include "sgpu_swap.h"

/* Limit maximum page count of deferred_freelist to 6 UHD frame bueffer size */
#define SGPU_PAGE_POOL_DEFERRED_FREE_MAX_PAGE_NR	(((3840 * 2160 * 4) / PAGE_SIZE) * 6)

static atomic_t sgpu_page_alloc_count[SGPU_PAGE_POOL_IDX_NR];

static const unsigned long sgpu_supported_page_order[] = { 0, 16 - PAGE_SHIFT, 21 - PAGE_SHIFT };

static int sgpu_page_pool_deferred_free_main(void *param)
{
	struct amdgpu_device *adev = (struct amdgpu_device *)param;
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	struct sgpu_page_pool_entry *deferred_freelist = &page_pool->deferred_freelist;
	struct sgpu_page_pool_entry *freelist;
	unsigned long page_count, page_size;
	LIST_HEAD(cleaning_list);
	struct page *p, *tmp;
	int index, order;

	while (!kthread_should_stop()) {
		wait_event_interruptible(page_pool->wait_free,
					 (kthread_should_stop() ||
					  atomic_read(&deferred_freelist->nr_pages)));

		if (kthread_should_stop())
			break;

		spin_lock(&page_pool->lock_deferred_freelist);
		list_splice_init(&deferred_freelist->pages, &cleaning_list);
		spin_unlock(&page_pool->lock_deferred_freelist);

		if (list_empty(&cleaning_list))
			continue;

		list_for_each_entry_safe(p, tmp, &cleaning_list, lru) {
			list_del(&p->lru);

			index = p->private;
			order = sgpu_supported_page_order[index];

			page_count = 1 << order;
			page_size = page_count * PAGE_SIZE;

			memset(page_address(p), 0, page_size);
			dma_sync_single_for_cpu(&sync_dev, page_to_phys(p),
						page_size, DMA_FROM_DEVICE);

			freelist = &page_pool->freelist[index];

			spin_lock(&page_pool->lock_freelist);
			list_add_tail(&p->lru, &freelist->pages);
			spin_unlock(&page_pool->lock_freelist);

			atomic_add(page_count, &freelist->nr_pages);
			atomic_sub(page_count, &deferred_freelist->nr_pages);
		}
	}

	return 0;
}

static void sgpu_page_pool_flush(struct amdgpu_device *adev)
{
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	struct page *p, *tmp;
	LIST_HEAD(free_list);
	int i;

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		struct sgpu_page_pool_entry *entry = &page_pool->freelist[i];
		int order = sgpu_supported_page_order[i];
		unsigned int nr_freed = 0;

		spin_lock(&page_pool->lock_freelist);
		list_splice_init(&entry->pages, &free_list);
		spin_unlock(&page_pool->lock_freelist);

		if (list_empty(&free_list))
			continue;

		list_for_each_entry_safe(p, tmp, &free_list, lru) {
			list_del(&p->lru);
			__free_pages(p, order);
			nr_freed += 1 << order;
		}
		atomic_sub(nr_freed, &entry->nr_pages);
	}
}

static unsigned long sgpu_page_pool_shrink_count(struct shrinker *s, struct shrink_control *sc)
{
	struct sgpu_page_pool *page_pool = (struct sgpu_page_pool *)s->private_data;
	unsigned long nr_total = 0;
	int i;

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++)
		nr_total += atomic_read(&page_pool->freelist[i].nr_pages);

	return nr_total ? nr_total : SHRINK_EMPTY;
}

static unsigned long sgpu_page_pool_shrink_scan(struct shrinker *s, struct shrink_control *sc)
{
	struct sgpu_page_pool *page_pool = (struct sgpu_page_pool *)s->private_data;
	long nr_to_scan = sc->nr_to_scan;
	long nr_total = 0;
	struct page *p, *tmp;
	int i;

	if (nr_to_scan == 0)
		return 0;

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		struct sgpu_page_pool_entry *freelist = &page_pool->freelist[i];
		unsigned int order = sgpu_supported_page_order[i];
		unsigned long page_count = 1 << order;

		spin_lock(&page_pool->lock_freelist);
		list_for_each_entry_safe(p, tmp, &freelist->pages, lru) {
			list_del(&p->lru);
			__free_pages(p, order);

			atomic_sub(page_count, &freelist->nr_pages);
			nr_to_scan -= page_count;
			nr_total += page_count;

			if (nr_to_scan <= 0) {
				spin_unlock(&page_pool->lock_freelist);
				goto scan_end;
			}
		}
		spin_unlock(&page_pool->lock_freelist);
	}

scan_end:
	trace_page_pool_shrink_scan(nr_total);

	return nr_total ? nr_total : SHRINK_STOP;
}

static ssize_t sgpu_page_pool_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	struct amdgpu_device *adev = container_of(kobj, struct amdgpu_device, sysfs_kobj);
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	const char *page_size = "4KB";
	ssize_t count = 0;
	size_t total = 0;
	unsigned int nr_page;
	int i, order;

	if (PAGE_SIZE == SZ_16K)
		page_size = "16KB";

	count += scnprintf(&buf[count], PAGE_SIZE - count,
			   "%8s     64KB      2MB    TOTAL\n", page_size);

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		order = sgpu_supported_page_order[i];
		nr_page = atomic_read(&page_pool->freelist[i].nr_pages);
		total += nr_page;
		count += scnprintf(&buf[count], PAGE_SIZE - count, "%8u ", nr_page >> order);
	}
	count += scnprintf(&buf[count], PAGE_SIZE - count, "%8zu\n", total);

	return count;
}
struct kobj_attribute attr_sgpu_page_pool = __ATTR_RO_MODE(sgpu_page_pool, 0440);

static ssize_t sgpu_page_pool_flush_store(struct kobject *kobj, struct kobj_attribute *attr,
					  const char *buf, size_t count)
{
	struct amdgpu_device *adev = container_of(kobj, struct amdgpu_device, sysfs_kobj);
	u32 val;
	int ret;

	ret = kstrtou32(buf, 0, &val);
	if (ret)
		return ret;

	sgpu_page_pool_flush(adev);

	return count;
}
struct kobj_attribute attr_sgpu_page_pool_flush = __ATTR_WO(sgpu_page_pool_flush);

static struct attribute *sgpu_page_pool_sysfs_entries[] = {
	&attr_sgpu_page_pool.attr,
	&attr_sgpu_page_pool_flush.attr,
	NULL,
};

static struct attribute_group sgpu_page_pool_sysfs_attr_group = {
	.attrs = sgpu_page_pool_sysfs_entries,
};

int sgpu_page_pool_init(struct amdgpu_device *adev)
{
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	int i, ret;
	cpumask_t cpu;
	struct sched_attr attr = {
		.sched_policy = SCHED_IDLE,
	};

	BUILD_BUG_ON(ARRAY_SIZE(sgpu_supported_page_order) != SGPU_PAGE_POOL_IDX_NR);

	spin_lock_init(&page_pool->lock_freelist);
	spin_lock_init(&page_pool->lock_deferred_freelist);

	init_waitqueue_head(&page_pool->wait_free);

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		atomic_set(&page_pool->freelist[i].nr_pages, 0);
		INIT_LIST_HEAD(&page_pool->freelist[i].pages);
	}

	atomic_set(&page_pool->deferred_freelist.nr_pages, 0);
	INIT_LIST_HEAD(&page_pool->deferred_freelist.pages);

	page_pool->shrinker = shrinker_alloc(0, "sgpu-page-pool-shrinker");
	if (!page_pool->shrinker) {
		dev_err(adev->dev, "Failed to alloc sgpu-page-pool-shrinker\n");
		return -ENOMEM;
	}

	page_pool->shrinker->count_objects = sgpu_page_pool_shrink_count;
	page_pool->shrinker->scan_objects = sgpu_page_pool_shrink_scan;
	page_pool->shrinker->private_data = page_pool;
	shrinker_register(page_pool->shrinker);

	ret = sysfs_create_group(&adev->sysfs_kobj, &sgpu_page_pool_sysfs_attr_group);
	if (ret) {
		dev_err(adev->dev, "Failed to create sysfs for sgpu page pool\n");
		goto error_sysfs;
	}

	page_pool->thread_deffered_free = kthread_run(sgpu_page_pool_deferred_free_main, adev,
						      "sgpu_page_pool_worker");
	if (IS_ERR(page_pool->thread_deffered_free)) {
		ret = PTR_ERR(page_pool->thread_deffered_free);
		page_pool->thread_deffered_free = NULL;
		dev_err(adev->dev, "Failed to create sgpu_page_pool_worker thread\n");
		goto error_thread;
	}

	/* Avoid running deferred_free task on big CPU and set very lower priority */
	sched_setattr_nocheck(page_pool->thread_deffered_free, &attr);
	cpumask_setall(&cpu);
	cpumask_clear_cpu(cpumask_last(&cpu), &cpu);
	ret = set_cpus_allowed_ptr(page_pool->thread_deffered_free, &cpu);
	if (ret)
		dev_warn(adev->dev, "Failed to set cpumask for sgpu_page_pool_worker thread\n");

	return 0;

error_thread:
	sysfs_remove_group(&adev->sysfs_kobj, &sgpu_page_pool_sysfs_attr_group);
error_sysfs:
	shrinker_free(page_pool->shrinker);

	return ret;
}

void sgpu_page_pool_fini(struct amdgpu_device *adev)
{
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	struct page *p, *tmp;
	int order;

	sysfs_remove_group(&adev->sysfs_kobj, &sgpu_page_pool_sysfs_attr_group);

	kthread_stop(page_pool->thread_deffered_free);

	shrinker_free(page_pool->shrinker);

	sgpu_page_pool_flush(adev);

	list_for_each_entry_safe(p, tmp, &page_pool->deferred_freelist.pages, lru) {
		order = sgpu_supported_page_order[p->private];
		list_del(&p->lru);
		dma_sync_single_for_cpu(&sync_dev, page_to_phys(p),
					1 << (order + PAGE_SHIFT), DMA_FROM_DEVICE);
		__free_pages(p, order);
	}
}

unsigned long sgpu_page_pool_get_page_count(struct amdgpu_device *adev)
{
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	unsigned long count = 0;
	int i;

	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++)
		count += atomic_read(&page_pool->freelist[i].nr_pages);

	return count;
}

static struct page *sgpu_page_pool_alloc_uswc_pages(struct sgpu_page_pool *page_pool,
						    gfp_t gfp_flags, int order_idx, bool swapin)
{
	struct sgpu_page_pool_entry *freelist = &page_pool->freelist[order_idx];
	int order = sgpu_supported_page_order[order_idx];
	struct page *p;

	spin_lock(&page_pool->lock_freelist);
	if (!list_empty(&freelist->pages)) {
		p = list_first_entry(&freelist->pages, struct page, lru);

		list_del(&p->lru);
		atomic_sub(1 << order, &freelist->nr_pages);
		spin_unlock(&page_pool->lock_freelist);

		trace_page_pool_alloc_page(order, true);

		return p;
	}
	spin_unlock(&page_pool->lock_freelist);

	p = alloc_pages(gfp_flags, order);
	/*
	 * There is also CPU cache flush after swap to flush dirty cache lines. So let's
	 * skip cache flush here.
	 */
	if (p && !swapin)
		dma_sync_single_for_cpu(&sync_dev, page_to_phys(p),
					1 << (order + PAGE_SHIFT), DMA_FROM_DEVICE);

	trace_page_pool_alloc_page(order, false);

	return p;
}

static void sgpu_page_pool_free_uswc_pages(struct sgpu_page_pool *page_pool,
					   struct page **pages, unsigned long nr_pages)
{
	struct sgpu_page_pool_entry *deferred_freelist = &page_pool->deferred_freelist;
	unsigned long freed_pages = 0;
	LIST_HEAD(page_list);

	if (atomic_read(&deferred_freelist->nr_pages) > SGPU_PAGE_POOL_DEFERRED_FREE_MAX_PAGE_NR) {
		while (nr_pages != freed_pages) {
			struct page *p = *pages;
			int order = sgpu_supported_page_order[p->private];
			unsigned long pgcount = 1 << order;

			atomic_dec(&sgpu_page_alloc_count[p->private]);
			dma_sync_single_for_cpu(&sync_dev, page_to_phys(p),
						pgcount * PAGE_SIZE, DMA_FROM_DEVICE);
			__free_pages(p, order);
			pages += pgcount;
			freed_pages += pgcount;
		}
		trace_page_pool_free_pages(freed_pages, false);
	} else {
		while (nr_pages != freed_pages) {
			struct page *p = *pages;
			unsigned long pgcount = 1 << sgpu_supported_page_order[p->private];

			list_add_tail(&p->lru, &page_list);

			atomic_dec(&sgpu_page_alloc_count[p->private]);
			pages += pgcount;
			freed_pages += pgcount;
		}
		trace_page_pool_free_pages(freed_pages, true);

		spin_lock(&page_pool->lock_deferred_freelist);
		list_splice_tail(&page_list, &deferred_freelist->pages);
		atomic_add(freed_pages, &deferred_freelist->nr_pages);
		spin_unlock(&page_pool->lock_deferred_freelist);

		wake_up(&page_pool->wait_free);
	}

	WARN_ON(nr_pages != freed_pages);
}

static void sgpu_free_pages(struct page **pages, unsigned long nr_pages)
{
	unsigned long freed_pages = 0;

	while (nr_pages != freed_pages) {
		struct page *p = *pages;
		int order = sgpu_supported_page_order[p->private];
		unsigned long pgcount = 1 << order;

		atomic_dec(&sgpu_page_alloc_count[p->private]);
		__free_pages(p, order);
		pages += pgcount;
		freed_pages += pgcount;
	}

	WARN_ON(nr_pages != freed_pages);
}

int sgpu_ttm_page_alloc(struct ttm_device *bdev, struct ttm_tt *tt)
{
	struct amdgpu_device *adev = amdgpu_ttm_adev(bdev);
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	unsigned int nr_remained = tt->num_pages;
	struct page **pages = tt->pages;
	gfp_t gfp_flags = (GFP_HIGHUSER & ~__GFP_RECLAIM) | __GFP_NOMEMALLOC |
			  __GFP_NORETRY | __GFP_NOWARN | __GFP_RETRY_MAYFAIL;
	struct page *p;
	int i, idx;
	bool swapin = !!(tt->page_flags & SGPU_TTM_TT_FLAG_SWAPPED);

	if (WARN_ON(!nr_remained || ttm_tt_is_populated(tt)))
		return -EINVAL;

	if (tt->page_flags & TTM_TT_FLAG_ZERO_ALLOC)
		gfp_flags |= __GFP_ZERO;

	for (idx = SGPU_PAGE_POOL_IDX_NR - 1; nr_remained > 0 && idx >= 0; idx--) {
		int order = sgpu_supported_page_order[idx];
		unsigned long nr_pages = 1 << order;

		if (0 == order) {
			gfp_flags = GFP_HIGHUSER;
			if (tt->page_flags & TTM_TT_FLAG_ZERO_ALLOC)
				gfp_flags |= __GFP_ZERO;
		}

		while (nr_remained >= nr_pages) {
			if (tt->caching == ttm_cached)
				p = alloc_pages(gfp_flags, order);
			else
				p = sgpu_page_pool_alloc_uswc_pages(page_pool, gfp_flags, idx,
								    swapin);
			if (!p)
				break;

			p->private = idx;
			for (i = 0; i < nr_pages; i++)
				pages[i] = &p[i];

			nr_remained -= nr_pages;
			pages += nr_pages;
			atomic_inc(&sgpu_page_alloc_count[idx]);
		}
	}

	if (nr_remained != 0) {
		pr_err("%s: failed to alloc %#x pages (%#x left)\n", __func__,
		       tt->num_pages, nr_remained);

		if (tt->caching == ttm_cached)
			sgpu_free_pages(tt->pages, tt->num_pages - nr_remained);
		else
			sgpu_page_pool_free_uswc_pages(page_pool, tt->pages,
						       tt->num_pages - nr_remained);
		return -ENOMEM;
	} else if (tt->dma_address) {
		int i;

		for (i = 0; i < tt->num_pages; i++) {
			tt->dma_address[i] = page_to_phys(tt->pages[i]);
		}
	}

	return 0;
}

void sgpu_ttm_free_pages(struct ttm_device *bdev, struct ttm_tt *tt)
{
	struct amdgpu_device *adev = amdgpu_ttm_adev(bdev);
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;

	if (tt->caching == ttm_cached)
		sgpu_free_pages(tt->pages, tt->num_pages);
	else
		sgpu_page_pool_free_uswc_pages(page_pool, tt->pages, tt->num_pages);
}

#ifdef CONFIG_DEBUG_FS
static int sgpu_page_pool_stat_show(struct seq_file *m, void *unused)
{
	struct amdgpu_device *adev = m->private;
	struct sgpu_page_pool *page_pool = &adev->mman.page_pool;
	const char *page_size = "4KB";
	size_t tmp, total = 0;
	unsigned int count;
	int i, order;

	if (PAGE_SIZE == SZ_16K)
		page_size = "16KB";

	seq_printf(m, "               %8s     64KB      2MB    Total\n", page_size);

	tmp = 0;
	seq_puts(m, "    Allocated:");
	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		order = sgpu_supported_page_order[i];
		count = atomic_read(&sgpu_page_alloc_count[i]);
		tmp += count << order;
		seq_printf(m, " %8u", count);
	}
	seq_printf(m, " %8zu\n", tmp);
	total += tmp;

	tmp = 0;
	seq_puts(m, "         Free:");
	for (i = 0; i < SGPU_PAGE_POOL_IDX_NR; i++) {
		order = sgpu_supported_page_order[i];
		count = atomic_read(&page_pool->freelist[i].nr_pages);
		tmp += count;
		seq_printf(m, " %8u", count >> order);
	}
	seq_printf(m, " %8zu\n", tmp);
	total += tmp;

	count = atomic_read(&page_pool->deferred_freelist.nr_pages);
	total += count;
	seq_printf(m, "Deferred Free: %u\n        Total: %zu\n", count, total);

	return 0;
}
DEFINE_SHOW_ATTRIBUTE(sgpu_page_pool_stat);

static struct dentry *debugfs_page_alloc;
void sgpu_debugfs_pagealloc_init(struct amdgpu_device *adev)
{
	debugfs_page_alloc = debugfs_create_file("page_alloc_stat", 0440,
				    adev_to_drm(adev)->render->debugfs_root,
				    adev, &sgpu_page_pool_stat_fops);
	if (debugfs_page_alloc)
		dev_err(adev->dev, "Failed to create 'page_alloc_stat' debugfs file\n");
}

#endif /* CONFIG_DEBUGFS */
