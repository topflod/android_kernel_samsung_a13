// SPDX-License-Identifier: GPL-2.0
/*
 * Keep everything that is written to the phone's storage in RAM. For test
 * images only.
 *
 * With CONFIG_A13_RAM_WRITES no write reaches the disk that
 * CONFIG_A13_RAM_WRITES_DISK names. The data goes to RAM, and reads get it back
 * from there. A restart brings the old state back. So Android can start from
 * the real partitions, /efs too, and cannot damage them.
 *
 * The hook is in submit_bio_noacct(), behind the partition remapping. So all
 * partitions share one tree, and sectors count from the start of the disk.
 * Commands that go around the block layer are refused in mmc_blk_ioctl_cmd(),
 * the RPMB's writes too unless CONFIG_A13_RAM_WRITES_RPMB is set.
 *
 * The partitions that CONFIG_A13_RAM_WRITES_EXCEPT names are written as usual.
 *
 * These are compile-time settings on purpose: nothing on the command line can
 * change them.
 */
#define pr_fmt(fmt) "a13-ram-writes: " fmt

#include <linux/bio.h>
#include <linux/blkdev.h>
#include <linux/highmem.h>
#include <linux/init.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/xarray.h>

#include "blk.h"

#define DISK		CONFIG_A13_RAM_WRITES_DISK
#define MAX_PAGES	((long)CONFIG_A13_RAM_WRITES_MAX_MB << (20 - PAGE_SHIFT))

/*
 * The index is the number of the 4K block. page->private has one bit for each
 * sector that was written. A page is never removed and a bit is never cleared.
 */
static DEFINE_XARRAY(ram_pages);
static atomic_long_t nr_ram_pages;

struct ram_read {
	struct bio		*orig;
	struct bvec_iter	iter;	/* the clone's own one moves on */
	struct bio		clone;	/* last, it has the vectors behind it */
};

static struct bio_set ram_read_set;

/* Returns the page of a 4K block, or NULL if the limit is reached */
static struct page *ram_page_get(pgoff_t idx)
{
	const gfp_t gfp = GFP_NOIO | __GFP_NOFAIL;
	struct page *page, *old;
	long nr;

	page = xa_load(&ram_pages, idx);
	if (page)
		return page;

	nr = atomic_long_inc_return(&nr_ram_pages);
	if (nr > MAX_PAGES) {
		atomic_long_dec(&nr_ram_pages);
		return NULL;
	}

	page = alloc_page(gfp);
	set_page_private(page, 0);
	old = xa_cmpxchg(&ram_pages, idx, NULL, page, gfp);
	if (old) {
		__free_page(page);
		atomic_long_dec(&nr_ram_pages);
		return xa_is_err(old) ? NULL : old;
	}

	if (!(nr % (SZ_64M >> PAGE_SHIFT)))
		pr_info("%ld MB written, limit %d MB\n",
			nr >> (20 - PAGE_SHIFT), CONFIG_A13_RAM_WRITES_MAX_MB);

	return page;
}

static blk_status_t ram_write(struct bio *bio)
{
	loff_t pos = (loff_t)bio->bi_iter.bi_sector << SECTOR_SHIFT;
	sector_t sector = bio->bi_iter.bi_sector;
	sector_t end = bio_end_sector(bio);
	struct bvec_iter iter;
	struct bio_vec bv;
	struct page *page;

	/* Get all pages first: a write is taken as a whole or not at all */
	for (; sector < end; sector = round_down(sector, PAGE_SECTORS) + PAGE_SECTORS) {
		if (!ram_page_get(sector >> PAGE_SECTORS_SHIFT)) {
			pr_err_ratelimited("full, a write of %u sectors at %llu is refused\n",
					   bio_sectors(bio), bio->bi_iter.bi_sector);
			return BLK_STS_NOSPC;
		}
	}

	bio_for_each_segment(bv, bio, iter) {
		unsigned int done = 0, len;

		for (; done < bv.bv_len; done += len, pos += len) {
			len = min_t(unsigned int, bv.bv_len - done,
				    PAGE_SIZE - offset_in_page(pos));
			page = xa_load(&ram_pages, pos >> PAGE_SHIFT);
			memcpy_page(page, offset_in_page(pos), bv.bv_page,
				    bv.bv_offset + done, len);
		}
	}

	/* The data before the bits, pairs with ram_valid() */
	smp_wmb();
	for (sector = bio->bi_iter.bi_sector; sector < end; sector++) {
		page = xa_load(&ram_pages, sector >> PAGE_SECTORS_SHIFT);
		if (!test_bit(sector & SECTOR_MASK, &page->private))
			set_bit(sector & SECTOR_MASK, &page->private);
	}

	return BLK_STS_OK;
}

/* The page if this sector was written */
static struct page *ram_valid(sector_t sector)
{
	struct page *page = xa_load(&ram_pages, sector >> PAGE_SECTORS_SHIFT);

	if (!page || !test_bit(sector & SECTOR_MASK, &page->private))
		return NULL;
	smp_rmb();
	return page;
}

/* Put what is in RAM over what came from the disk. Also runs in interrupts. */
static void ram_read_copy(struct bio *bio, struct bvec_iter start)
{
	loff_t pos = (loff_t)start.bi_sector << SECTOR_SHIFT;
	struct bvec_iter iter;
	struct bio_vec bv;

	__bio_for_each_segment(bv, bio, iter, start) {
		unsigned int done = 0, len;

		for (; done < bv.bv_len; done += len, pos += len) {
			struct page *page = ram_valid(pos >> SECTOR_SHIFT);

			len = min_t(unsigned int, bv.bv_len - done,
				    SECTOR_SIZE - (pos & (SECTOR_SIZE - 1)));
			if (page)
				memcpy_page(bv.bv_page, bv.bv_offset + done,
					    page, offset_in_page(pos), len);
		}
		flush_dcache_page(bv.bv_page);
	}
}

static void ram_read_end_io(struct bio *clone)
{
	struct ram_read *rr = container_of(clone, struct ram_read, clone);
	struct bio *bio = rr->orig;

	bio->bi_status = clone->bi_status;
	if (!bio->bi_status)
		ram_read_copy(bio, rr->iter);
	bio_put(clone);
	bio_endio(bio);
}

/* Returns the bio to send to the disk, or NULL if RAM had all of it */
static struct bio *ram_read(struct bio *bio)
{
	sector_t sector = bio->bi_iter.bi_sector, end = bio_end_sector(bio);
	unsigned int hits = 0;
	struct ram_read *rr;
	struct bio *clone;

	for (; sector < end; sector++)
		hits += !!ram_valid(sector);

	if (!hits)
		return bio;

	if (hits == bio_sectors(bio)) {
		ram_read_copy(bio, bio->bi_iter);
		bio_endio(bio);
		return NULL;
	}

	clone = bio_alloc_clone(bio->bi_bdev, bio, GFP_NOIO, &ram_read_set);
	rr = container_of(clone, struct ram_read, clone);
	rr->orig = bio;
	rr->iter = bio->bi_iter;
	clone->bi_end_io = ram_read_end_io;
	return clone;
}

/*
 * True if the partition is in the list of those that are written as usual. The
 * name is the one in the GPT. A partition without a name stays protected, and
 * so does access through the whole disk.
 */
static bool written_as_usual(struct block_device *bdev)
{
	const char *p = CONFIG_A13_RAM_WRITES_EXCEPT;
	const char *name;
	size_t len;

	if (!bdev_is_partition(bdev) || !bdev->bd_meta_info)
		return false;

	name = bdev->bd_meta_info->volname;
	while (*p) {
		p = skip_spaces(p);
		len = strcspn(p, " ");
		if (len && strlen(name) == len && !memcmp(p, name, len))
			return true;
		p += len;
	}
	return false;
}

/* Say once for each partition that its writes are not real */
static void ram_write_note(struct block_device *bdev)
{
	static DECLARE_BITMAP(noted, 128);
	unsigned int nr = bdev_partno(bdev);

	if (nr < 128 && !test_and_set_bit(nr, noted))
		pr_info("partition %u (%s) is written to RAM only\n", nr,
			bdev->bd_meta_info ? (char *)bdev->bd_meta_info->volname : "?");
}

/*
 * Called with every bio on its way to a driver. Returns the bio to go on with,
 * or NULL if it is done.
 */
struct bio *a13_ram_writes_bio(struct bio *bio)
{
	const char *name = bio->bi_bdev->bd_disk->disk_name;

	if (!str_has_prefix(name, DISK))
		return bio;

	/* The boot areas (mmcblk0boot0) hold the bootloader: just no writes */
	if (strcmp(name, DISK)) {
		if (!op_is_write(bio_op(bio)))
			return bio;
		pr_err_ratelimited("write to %s refused\n", name);
		bio->bi_status = BLK_STS_IOERR;
		bio_endio(bio);
		return NULL;
	}

	if (written_as_usual(bio->bi_bdev))
		return bio;

	switch (bio_op(bio)) {
	case REQ_OP_READ:
		return ram_read(bio);
	case REQ_OP_WRITE:
		if (bio_sectors(bio)) {
			ram_write_note(bio->bi_bdev);
			bio->bi_status = ram_write(bio);
		}
		break;
	case REQ_OP_DISCARD:
	case REQ_OP_SECURE_ERASE:
		/* No one may count on what a discarded sector reads as */
		break;
	case REQ_OP_WRITE_ZEROES:
		/* The caller writes pages of zeroes then */
		bdev_get_queue(bio->bi_bdev)->limits.max_write_zeroes_sectors = 0;
		bio->bi_status = BLK_STS_NOTSUPP;
		break;
	default:
		bio->bi_status = BLK_STS_NOTSUPP;
		break;
	}

	bio_endio(bio);
	return NULL;
}

static int __init a13_ram_writes_init(void)
{
	pr_info("writes to %s stay in RAM, up to %d MB, except: %s\n", DISK,
		CONFIG_A13_RAM_WRITES_MAX_MB, CONFIG_A13_RAM_WRITES_EXCEPT);
	return bioset_init(&ram_read_set, BIO_POOL_SIZE,
			   offsetof(struct ram_read, clone), 0);
}

/* Before the block drivers */
subsys_initcall(a13_ram_writes_init);
