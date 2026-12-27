// SPDX-License-Identifier: GPL-2.0
/*
 * A13 debug kernels: find register accesses to a power domain that is off.
 *
 * On the phone such an access is an external abort. The emulator answers it
 * like any other, so the check is done here, with the state that the power
 * domain driver has set last.
 */
#define __DISABLE_TRACE_MMIO__
#include <linux/bug.h>
#include <linux/export.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <asm/sysreg.h>

static struct {
	const char *name;
	phys_addr_t start, end;
	bool off;
	int hits;
} blk[] = {
	{ "pd-aud",	0x14800000, 0x14c00000 },
	{ "pd-is",	0x14400000, 0x14800000 },
	{ "pd-hsi",	0x13400000, 0x13800000 },
	{ "pd-g3d",	0x11400000, 0x11800000 },
	{ "pd-mfcmscl",	0x12c00000, 0x13000000 },
	{ "pd-dpu",	0x13000000, 0x13400000 },
	/* where the emulator has its stand-ins for the GPU and USB registers */
	{ "pd-g3d",	0x7e000000, 0x7e005000 },
	{ "pd-hsi",	0x7e100000, 0x7e110000 },
};

static bool any_off;

void a13_pd_check_set(const char *name, bool on);
void a13_pd_check_set(const char *name, bool on)
{
	bool any = false;
	int i;

	for (i = 0; i < ARRAY_SIZE(blk); i++) {
		if (!strcmp(blk[i].name, name))
			WRITE_ONCE(blk[i].off, !on);
		any |= blk[i].off;
	}
	WRITE_ONCE(any_off, any);
	/* proves that the check has seen this domain go off */
	pr_info("a13pd: %s %s\n", name, on ? "on" : "off");
}

void a13_pd_check(const volatile void __iomem *addr, unsigned long ip);
void a13_pd_check(const volatile void __iomem *addr, unsigned long ip)
{
	unsigned long flags, par;
	phys_addr_t pa;
	int i;

	if (!READ_ONCE(any_off))
		return;

	local_irq_save(flags);
	asm volatile("at s1e1r, %0" : : "r" (addr));
	isb();
	par = read_sysreg_par();
	local_irq_restore(flags);
	if (par & 1)
		return;
	pa = (par & GENMASK_ULL(47, 12)) | ((unsigned long)addr & ~PAGE_MASK);

	for (i = 0; i < ARRAY_SIZE(blk); i++) {
		if (pa < blk[i].start || pa >= blk[i].end || !READ_ONCE(blk[i].off))
			continue;
		if (blk[i].hits++ < 300) {
			pr_err("a13pd: %s is off, access to %pa from %pS\n", blk[i].name, &pa, (void *)ip);
			dump_stack();
		}
	}
}
EXPORT_SYMBOL_GPL(a13_pd_check);
