// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2023 Samsung Electronics Co., Ltd.
 *               http://www.samsung.com
 */

#include <linux/pm_runtime.h>
#include <linux/debugfs.h>
#include <trace/events/power.h>

#include "soc15_common.h"

#include "gc/gc_10_4_0_offset.h"
#include "gc/gc_10_4_0_sh_mask.h"
#include "amdgpu.h"
#include "amdgpu_trace.h"
#include "vangogh_lite_reg.h"
#include "sgpu_debug.h"
#include "sgpu_sysfs.h"

#define RLC_SAFE_MODE_ENTRY_DONE    0x2
#define RLC_SAFE_MODE_EXIT_DONE     0x0

#define RLC_SAFE_MODE_POLLING_TIME_US	(1000)

#define IFPO_COUNT_KERNEL		0x00000001
#define IFPO_COUNT_KERNEL_MASK		0x000000FF
#define IFPO_COUNT_KERNEL_SHIFT		0
#define IFPO_COUNT_DEVFREQ		0x00002000
#define IFPO_COUNT_DEVFREQ_MASK		0x00002000
#define IFPO_COUNT_DEVFREQ_SHIFT	13
#define IFPO_COUNT_DEBUGFS		0x00004000
#define IFPO_COUNT_DEBUGFS_MASK		0x00004000
#define IFPO_COUNT_DEBUGFS_SHIFT	14
#define IFPO_COUNT_SYSFS		0x00008000
#define IFPO_COUNT_SYSFS_MASK		0x00008000
#define IFPO_COUNT_SYSFS_SHIFT		15
#define IFPO_COUNT_USER			0x00010000
#define IFPO_COUNT_USER_MASK		0x7FFF0000
#define IFPO_COUNT_USER_SHIFT		16

void sgpu_bg3d_pwrctl_ctl2_write(struct amdgpu_device *adev, u32 mask, u32 value)
{
	static DEFINE_SPINLOCK(lock);
	void *addr = adev->pm.pmu_mmio;
	unsigned long flags;
	u32 data;

	spin_lock_irqsave(&lock, flags);

	data = readl_relaxed(addr + BG3D_PWRCTL_CTL2_OFFSET);
	data &= ~mask;
	data |= (mask & value);
	writel_relaxed(data, addr + BG3D_PWRCTL_CTL2_OFFSET);

	spin_unlock_irqrestore(&lock, flags);
}

uint32_t sgpu_ifpo_get_hw_lock_value(struct amdgpu_device *adev)
{
	return ((readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET) &
			BG3D_PWRCTL_STATUS_LOCK_VALUE_MASK) >>
			BG3D_PWRCTL_STATUS_LOCK_VALUE__SHIFT);
}

static void sgpu_ifpo_wait_rlc_safemode(struct amdgpu_device *adev, uint32_t val)
{
	int timeout_us = RLC_SAFE_MODE_POLLING_TIME_US;
	uint32_t rdata = 0;

	/* wait for RLC_SAFE_MODE */
	while (timeout_us-- > 0) {
		rdata = RREG32_SOC15(GC, 0, mmRLC_SAFE_MODE);
		if (rdata == val)
			return;
		udelay(1);
	}

	DRM_ERROR("HW defect detected: timeout, mmRLC_SAFE_MODE(0x%x/0x%x)", val, rdata);
	sgpu_debug_snapshot_expire_watchdog(adev, "GPU RLC safemode timeout");
}

/*
 * IFPO hw automation APIs
 * There are two types of hw auto ifpo: full/half automation
 *
 * IFPO Full automation
 * After IFPO initialization is in progress, GPU will be able to enter IFPO.
 * It means that GPU would enter IFPO as long as it is in idle state for a
 * certain amount of time. And driver simply needs to submit new transactions
 * to wake up GPU from IFPO.
 *
 * IFPO half automation
 * GPU can go to IFPO power off state if HW counter gets 0. The driver should
 * specify periods which GPU must be powered on, by using lock/unlock function.
 */

static void sgpu_ifpo_hw_auto_enable(struct amdgpu_device *adev)
{
	uint32_t data = 0;

	/* Enable CP interrupts */
	data = RREG32_SOC15(GC, 0, mmCP_INT_CNTL);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CMP_BUSY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CNTX_BUSY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CNTX_EMPTY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, GFX_IDLE_INT_ENABLE, 1);
	WREG32_SOC15(GC, 0, mmCP_INT_CNTL, data);

	/* Enabling Save/Restore FSM */
	data = REG_SET_FIELD(0, RLC_SRM_CNTL, SRM_ENABLE, 1);
	data = REG_SET_FIELD(data, RLC_SRM_CNTL, AUTO_INCR_ADDR, 1);
	WREG32_SOC15(GC, 0, mmRLC_SRM_CNTL, data);

	/* RLC Safe mode entry */
	data = REG_SET_FIELD(0, RLC_SAFE_MODE, CMD, 1);
	data = REG_SET_FIELD(data, RLC_SAFE_MODE, MESSAGE, 1);
	WREG32_SOC15(GC, 0, mmRLC_SAFE_MODE, data);

	/* check RLC Safe mode entry */
	sgpu_ifpo_wait_rlc_safemode(adev, RLC_SAFE_MODE_ENTRY_DONE);

	/* Initialize PM/IFPO registers */
	WREG32_SOC15(GC, 0, mmRLC_GPM_TIMER_INT_3, 0x186A);	// GFXOFF timer – 250us

	if (atomic_read(&adev->ifpo.count) > IFPO_COUNT_KERNEL_MASK)
		data = REG_SET_FIELD(0, RLC_PG_CNTL, GFX_POWER_GATING_ENABLE, 0);
	else
		data = REG_SET_FIELD(0, RLC_PG_CNTL, GFX_POWER_GATING_ENABLE, 1);
	WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, data);

	/* Default IFPO enable setting */
	sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_COLDVSGFXOFF__MASK |
					   BG3D_PWRCTL_CTL2_GPURETEN_B__MASK |
					   BG3D_PWRCTL_CTL2_FAXI_MODE__MASK |
					   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
				    ((1 << BG3D_PWRCTL_CTL2_COLDVSGFXOFF__SHIFT) |
				     (1 << BG3D_PWRCTL_CTL2_FAXI_MODE__SHIFT) |
				     (1 << BG3D_PWRCTL_CTL2_PMU_INTF_EN__SHIFT)));

	/* RLC Safe mode exit */
	data = REG_SET_FIELD(0, RLC_SAFE_MODE, CMD, 1);
	WREG32_SOC15(GC, 0, mmRLC_SAFE_MODE, data);

	/* check RLC Safe mode exit */
	sgpu_ifpo_wait_rlc_safemode(adev, RLC_SAFE_MODE_EXIT_DONE);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO hw auto init");
}

static void sgpu_ifpo_hw_auto_reset(struct amdgpu_device *adev)
{
	sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_COLDVSGFXOFF__MASK |
					   BG3D_PWRCTL_CTL2_GPURETEN_B__MASK |
					   BG3D_PWRCTL_CTL2_FAXI_MODE__MASK |
					   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
				    (1 << BG3D_PWRCTL_CTL2_GPURETEN_B__SHIFT));
}

static inline bool __sgpu_ifpo_hw_auto_lock(struct amdgpu_device *adev)
{
	void *addr = adev->pm.pmu_mmio;
	uint32_t gpu_status = 0, data = 0, lock_value = 0;
	bool gpu_wakeup = false;

	gpu_status = readl_relaxed(addr + BG3D_PWRCTL_LOCK_OFFSET);
	lock_value = (gpu_status & BG3D_PWRCTL_LOCK_LOCK_VALUE_MASK)
				>> BG3D_PWRCTL_LOCK_LOCK_VALUE__SHIFT;

	/* Check if GPU was already powered off or middle of powering down */
	if ((gpu_status & BG3D_PWRCTL_LOCK_GPU_READY_MASK) == 0) {
		do {
			/* Dummy write to wake up GPU and disable power gating */
			WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, 0x0);
			/* Increase lock counter */
			gpu_status = readl(addr + BG3D_PWRCTL_LOCK_OFFSET);
		} while ((gpu_status & BG3D_PWRCTL_LOCK_GPU_READY_MASK) == 0);

		/* Mask syndrome not included in IFPO restore/save list */
		sgpu_hang_detector_set_syndrome_masking(adev);

		/* Enable Power Gating */
		data = REG_SET_FIELD(0, RLC_PG_CNTL, GFX_POWER_GATING_ENABLE, 1);
		WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, data);

		gpu_wakeup = true;

		vangogh_lite_set_didt_edc(adev, 0);

		sgpu_dgs_trace_se_mode(adev, false);
	}

	trace_sgpu_ifpo_power_on(gpu_wakeup);

	if (gpu_wakeup || (lock_value == 0x1))
		trace_clock_set_rate("GPU Power state", 2, 0);

	return gpu_wakeup;
}

static void sgpu_ifpo_hw_auto_lock(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	void *addr = adev->pm.pmu_mmio;
	int count;
	bool gpu_wakeup;

	if (addr == NULL)
		return;

	gpu_wakeup = __sgpu_ifpo_hw_auto_lock(adev);
	count = atomic_add_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER,
			"IFPO LOCK : hw(%#x) sw(%#x) wakeup(%u)",
			sgpu_ifpo_get_hw_lock_value(adev), count, gpu_wakeup);
}

static inline void __sgpu_ifpo_hw_auto_unlock(struct amdgpu_device *adev)
{
	void *addr = adev->pm.pmu_mmio;
	uint32_t hw_counter;

	/* Decrease lock counter */
	writel_relaxed(0x0, addr + BG3D_PWRCTL_LOCK_OFFSET);

	hw_counter = sgpu_ifpo_get_hw_lock_value(adev);
	trace_sgpu_ifpo_power_off(hw_counter);

	if (hw_counter == 0)
		trace_clock_set_rate("GPU Power state", 1, 0);
}

static void sgpu_ifpo_hw_auto_unlock(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	void *addr = adev->pm.pmu_mmio;
	int count;

	if (addr == NULL)
		return;

	__sgpu_ifpo_hw_auto_unlock(adev);
	count = atomic_sub_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO UNLOCK : hw(%#x) sw(%#x)",
			sgpu_ifpo_get_hw_lock_value(adev), count);
}

static void sgpu_ifpo_hw_auto_suspend(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	int count = atomic_add_return(IFPO_COUNT_KERNEL, &ifpo->count);

	/* GPU should be IFPO power on state before entering suspend */
	__sgpu_ifpo_hw_auto_lock(adev);
	/* reset ColdGfxOff = 2'b00 before entering suspend */
	sgpu_ifpo_hw_auto_reset(adev);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO SUSPEND : hw(%#x) sw(%#x)",
			sgpu_ifpo_get_hw_lock_value(adev), count);
}

static void sgpu_ifpo_hw_auto_resume(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	void *addr = adev->pm.pmu_mmio;
	int ifpo_count = atomic_sub_return(IFPO_COUNT_KERNEL, &ifpo->count);
	int disable_count = 0;

	/*
	 * hw counter could be reset if GPU has been entered sleep mode,
	 * it's needed to clear both counters
	 */
	writel_relaxed(~0, addr + BG3D_PWRCTL_LOCK_OFFSET);

	disable_count += (ifpo_count & IFPO_COUNT_USER_MASK) >> IFPO_COUNT_USER_SHIFT;
	disable_count += (ifpo_count & IFPO_COUNT_DEBUGFS_MASK) >> IFPO_COUNT_DEBUGFS_SHIFT;
	disable_count += (ifpo_count & IFPO_COUNT_SYSFS_MASK) >> IFPO_COUNT_SYSFS_SHIFT;
	disable_count += (ifpo_count & IFPO_COUNT_DEVFREQ_MASK) >> IFPO_COUNT_DEVFREQ_SHIFT;

	while (disable_count--)
		__sgpu_ifpo_hw_auto_lock(adev);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO RESUME : hw(%#x) sw(%#x)",
			sgpu_ifpo_get_hw_lock_value(adev), ifpo_count);
}

static void sgpu_ifpo_hw_auto_user_disable(struct amdgpu_device *adev, int count, bool disable)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	int ifpo_count, pm_rc;

	ifpo_count = disable ? atomic_add_return(count, &ifpo->count) :
				atomic_sub_return(count, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO USER DISABLE : count(%#x)", ifpo_count);

	pm_rc = pm_runtime_get_if_active(adev_to_drm(adev)->dev);
	if (pm_rc <= 0)
		return;

	if (disable)
		/* Increase lock counter to disable IFPO */
		__sgpu_ifpo_hw_auto_lock(adev);
	else
		/* Decrease lock counter to enable IFPO */
		__sgpu_ifpo_hw_auto_unlock(adev);

	if (ifpo_count <= IFPO_COUNT_KERNEL_MASK)
		/* Enable power gating when IFPO enabled back */
		WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, 0x1);
	else
		/* Disable power gating to keep CGCG state during GPU idle state */
		WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, 0x0);

	if (pm_rc == 1)
		pm_runtime_put_autosuspend(adev_to_drm(adev)->dev);
}

static void sgpu_ifpo_hw_auto_force_enter(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	u32 gpu_status, timeout = 100;
	bool succeed = true;

	if (atomic_read(&ifpo->count) > IFPO_COUNT_KERNEL_MASK) {
		dev_warn(adev->dev, "%s: skip forced IFPO, count(%#x)\n",
			 __func__, atomic_read(&ifpo->count));
		return;
	}

	/* Wait until HW counter gets 0 */
	wait_event(ifpo->wait_force_idle, !sgpu_ifpo_get_hw_lock_value(adev));

	do {
		udelay(10);
		gpu_status = readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET);
	} while (timeout-- && (gpu_status & BG3D_PWRCTL_STATUS_GPU_READY_MASK));

	if (gpu_status & BG3D_PWRCTL_STATUS_GPU_READY_MASK) {
		dev_err(adev->dev,
			"%s: IFPO failed, BG3D_PWRCTL_STATUS(%#010x) BG3D_PWRCTL_CTL2(%#010x)\n",
			__func__, readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET),
			readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_CTL2_OFFSET));
		succeed = false;
	}

	trace_sgpu_ifpo_power_off(0);
	trace_clock_set_rate("GPU Power state", 1, 0);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER,
			"IFPO FORCE ENTER : hw(%#x) sw(%#x) succeed(%u) polling time %uus",
			sgpu_ifpo_get_hw_lock_value(adev), atomic_read(&ifpo->count),
			succeed, (100 - timeout) * 10);
}

static void sgpu_ifpo_hw_auto_force_exit(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	void *addr = adev->pm.pmu_mmio;
	int count, ifpo_count = atomic_read(&ifpo->count);

	if (ifpo_count > IFPO_COUNT_KERNEL_MASK)
		return;

	count = ifpo_count & IFPO_COUNT_KERNEL_MASK;
	if (count > 0) {
		__sgpu_ifpo_hw_auto_lock(adev);

		/* Restore IFPO HW counter */
		while (count--)
			readl_relaxed(addr + BG3D_PWRCTL_LOCK_OFFSET);

		__sgpu_ifpo_hw_auto_unlock(adev);
	}

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER,
			"IFPO FORCE EXIT : hw(%#x) sw(%#x)",
			sgpu_ifpo_get_hw_lock_value(adev),
			atomic_read(&ifpo->count));
}

static struct sgpu_ifpo_func sgpu_ifpo_full_func = {
	.enable = sgpu_ifpo_hw_auto_enable,
	.suspend = sgpu_ifpo_hw_auto_suspend,
	.resume = sgpu_ifpo_hw_auto_resume,
	.lock = NULL,
	.unlock = NULL,
	.reset = sgpu_ifpo_hw_auto_reset,
	.user_disable = sgpu_ifpo_hw_auto_user_disable,
	.force_enter = sgpu_ifpo_hw_auto_force_enter,
	.force_exit = sgpu_ifpo_hw_auto_force_exit,
};

static struct sgpu_ifpo_func sgpu_ifpo_half_func = {
	.enable = sgpu_ifpo_hw_auto_enable,
	.suspend = sgpu_ifpo_hw_auto_suspend,
	.resume = sgpu_ifpo_hw_auto_resume,
	.lock = sgpu_ifpo_hw_auto_lock,
	.unlock = sgpu_ifpo_hw_auto_unlock,
	.reset = sgpu_ifpo_hw_auto_reset,
	.user_disable = sgpu_ifpo_hw_auto_user_disable,
	.force_enter = sgpu_ifpo_hw_auto_force_enter,
	.force_exit = sgpu_ifpo_hw_auto_force_exit,
};

/*
 * IFPO abort APIs
 * The driver can request IFPO power on even if IFPO power down sequence is
 * running. PMU abort function is required to support this strategy.
 */

static void sgpu_ifpo_abort_enable(struct amdgpu_device *adev)
{
	uint32_t data = 0;

	// Enable CP interrupt configuration
	data = RREG32_SOC15(GC, 0, mmCP_INT_CNTL);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CMP_BUSY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CNTX_BUSY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, CNTX_EMPTY_INT_ENABLE, 1);
	data = REG_SET_FIELD(data, CP_INT_CNTL, GFX_IDLE_INT_ENABLE, 1);
	WREG32_SOC15(GC, 0, mmCP_INT_CNTL, data);

	// RLC Safe mode entry
	data = REG_SET_FIELD(0, RLC_SAFE_MODE, CMD, 1);
	data = REG_SET_FIELD(data, RLC_SAFE_MODE, MESSAGE, 1);
	WREG32_SOC15(GC, 0, mmRLC_SAFE_MODE, data);

	/* check RLC Safe mode entry */
	sgpu_ifpo_wait_rlc_safemode(adev, RLC_SAFE_MODE_ENTRY_DONE);

	// Initialize PM/IFPO registers
	WREG32_SOC15(GC, 0, mmRLC_GPM_TIMER_INT_3, 0x800);

	if (atomic_read(&adev->ifpo.count) > IFPO_COUNT_KERNEL_MASK)
		data = REG_SET_FIELD(0, RLC_PG_CNTL, GFX_POWER_GATING_ENABLE, 0);
	else
		data = REG_SET_FIELD(0, RLC_PG_CNTL, GFX_POWER_GATING_ENABLE, 1);
	WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, data);

	sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_COLDVSGFXOFF__MASK |
					   BG3D_PWRCTL_CTL2_GPURETEN_B__MASK |
					   BG3D_PWRCTL_CTL2_FAXI_MODE__MASK),
				    ((1 << BG3D_PWRCTL_CTL2_COLDVSGFXOFF__SHIFT) |
				     (1 << BG3D_PWRCTL_CTL2_FAXI_MODE__SHIFT)));

	data = REG_SET_FIELD(0, RLC_SAFE_MODE, CMD, 1);
	WREG32_SOC15(GC, 0, mmRLC_SAFE_MODE, data);

	/* check RLC Safe mode exit */
	sgpu_ifpo_wait_rlc_safemode(adev, RLC_SAFE_MODE_EXIT_DONE);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO abort init");
}

static void sgpu_ifpo_abort_reset(struct amdgpu_device *adev)
{
	sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_COLDVSGFXOFF__MASK |
					   BG3D_PWRCTL_CTL2_GPURETEN_B__MASK |
					   BG3D_PWRCTL_CTL2_FAXI_MODE__MASK |
					   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
				    (1 << BG3D_PWRCTL_CTL2_GPURETEN_B__SHIFT));
}

static void __sgpu_ifpo_abort_power_on(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	void *addr = adev->pm.pmu_mmio;
	uint32_t gpu_status, data, timeout;

	if (ifpo->state)
		return;

	trace_clock_set_rate("GPU Power state", 2, 0);

	gpu_status = readl(addr + BG3D_PWRCTL_LOCK_OFFSET);

	if (gpu_status & BG3D_PWRCTL_LOCK_GPU_READY_MASK) {
		/* Disable IFPO */
		sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_GPUPWRREQ__MASK |
						   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
					    (1 << BG3D_PWRCTL_CTL2_GPUPWRREQ__SHIFT));

		/* Decrement lock counter */
		writel(0x0, addr + BG3D_PWRCTL_LOCK_OFFSET);

		trace_sgpu_ifpo_power_on(0);
	} else {
		do {
			gpu_status = readl(addr + BG3D_PWRCTL_STATUS_OFFSET);
		} while ((gpu_status & (BG3D_PWRCTL_STATUS_GPUPWRREQ_VALUE_MASK |
					BG3D_PWRCTL_STATUS_GPUPWRACK_MASK)) != 0);

		/* Disable IFPO, and keep GPUPWRREQ=0 */
		sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_GPUPWRREQ__MASK |
						   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK), 0);

		/* Set GPUPWRREQ=1 */
		sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_GPUPWRREQ__MASK |
						   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
					    (1 << BG3D_PWRCTL_CTL2_GPUPWRREQ__SHIFT));

		/* PMUCAL_WAIT has 200ms for timeout */
		timeout = 200000;
		do {
			udelay(1);
			--timeout;
			gpu_status = readl(addr + BG3D_PWRCTL_STATUS_OFFSET);
		} while ((gpu_status & BG3D_PWRCTL_STATUS_GPUPWRACK_MASK) == 0
				&& timeout > 0);

		if (!timeout) {
			DRM_ERROR("GPUPWRACK timeout! BG3D_PWRCTL_STATUS = %#010x", gpu_status);
			sgpu_debug_snapshot_expire_watchdog(adev, "GPU IFPO GPUPWRACK timeout");
		}

		trace_sgpu_ifpo_power_on(1);

		/* No need to decrement lock counter since IFPO is disabled
		 * before power-on, hence BG3D_PWRCTL_STATUS was polled.
		 * 2ms timeout is added to prevent infinite loop.
		 */
		timeout = 2000;
		do {
			udelay(1);
			--timeout;
			gpu_status = readl(addr + BG3D_PWRCTL_STATUS_OFFSET);
		} while ((gpu_status & BG3D_PWRCTL_STATUS_GPU_READY_MASK) == 0
				&& timeout > 0);

		if (!timeout) {
			DRM_ERROR("GPU_READY timeout! BG3D_PWRCTL_STATUS = %#010x", gpu_status);
			sgpu_debug_snapshot_expire_watchdog(adev, "GPU IFPO GPU_READY timeout");
		}

		/* Mask syndrome not included in IFPO restore/save list */
		sgpu_hang_detector_set_syndrome_masking(adev);

		vangogh_lite_set_didt_edc(adev, 0);

		sgpu_dgs_trace_se_mode(adev, false);
	}

	data = REG_SET_FIELD(0, RLC_SRM_CNTL, AUTO_INCR_ADDR, 1);
	WREG32_SOC15(GC, 0, mmRLC_SRM_CNTL, data);

	ifpo->state = true;

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO POWER ON");
}

static void sgpu_ifpo_abort_lock(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	unsigned long flags;
	int count;

	if (!adev->probe_done)
		return;

	spin_lock_irqsave(&ifpo->lock, flags);

	__sgpu_ifpo_abort_power_on(adev);
	count = atomic_add_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO POWER ON : count(%#x)", count);

	spin_unlock_irqrestore(&ifpo->lock, flags);
}

static void __sgpu_ifpo_abort_power_off(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	uint32_t data;

	if (!ifpo->state)
		return;

	data = REG_SET_FIELD(0, RLC_SRM_CNTL, SRM_ENABLE, 1);
	data = REG_SET_FIELD(data, RLC_SRM_CNTL, AUTO_INCR_ADDR, 1);
	WREG32_SOC15(GC, 0, mmRLC_SRM_CNTL, data);

	/* Directly power off instead of using PMUCAL */
	sgpu_bg3d_pwrctl_ctl2_write(adev, (BG3D_PWRCTL_CTL2_GPUPWRREQ__MASK |
					   BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK),
				    (1 << BG3D_PWRCTL_CTL2_PMU_INTF_EN__SHIFT));

	ifpo->state = false;

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO POWER OFF");

	trace_sgpu_ifpo_power_off(0);
	trace_clock_set_rate("GPU Power state", 1, 0);
}

static void sgpu_ifpo_abort_unlock(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	unsigned long flags;
	int count;

	if (!adev->probe_done)
		return;

	spin_lock_irqsave(&ifpo->lock, flags);

	count = atomic_sub_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO COUNT DEC : count(%#x)", count);

	if (atomic_read(&ifpo->count) > 0)
		goto out;

	if ((atomic_read(&adev->pc_count) != 0) ||
	    (atomic_read(&adev->sqtt_count) != 0)) {
		SGPU_LOG(adev, DMSG_INFO, DMSG_POWER,
				"skip : pc_count %d sqtt_count %d",
				atomic_read(&adev->pc_count),
				atomic_read(&adev->sqtt_count));
		goto out;
	}

	__sgpu_ifpo_abort_power_off(adev);
out:
	spin_unlock_irqrestore(&ifpo->lock, flags);
}

static void sgpu_ifpo_abort_suspend(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	unsigned long flags;
	int count;

	if (!adev->probe_done)
		return;

	spin_lock_irqsave(&ifpo->lock, flags);

	count = atomic_add_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO SUSPEND : count(%#x)", count);

	/* GPU should be in IFPO power on state before entering suspend */
	__sgpu_ifpo_abort_power_on(adev);

	/* reset ColdGfxOff = 2'b00 before entering suspend */
	sgpu_ifpo_abort_reset(adev);

	spin_unlock_irqrestore(&ifpo->lock, flags);
}

static void sgpu_ifpo_abort_resume(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	int count = atomic_sub_return(IFPO_COUNT_KERNEL, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO RESUME : count(%#x)", count);
}

static void sgpu_ifpo_abort_user_disable(struct amdgpu_device *adev, int count, bool disable)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	int ifpo_count, pm_rc;
	unsigned long flags;

	ifpo_count = disable ? atomic_add_return(count, &ifpo->count) :
				atomic_sub_return(count, &ifpo->count);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO USER DISABLE : count(%#x)", ifpo_count);

	pm_rc = pm_runtime_get_if_active(adev->dev);
	if (pm_rc <= 0)
		return;

	if (ifpo_count <= IFPO_COUNT_KERNEL_MASK)
		/* Enable power gating when IFPO enabled back */
		WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, 0x1);
	else {
		spin_lock_irqsave(&ifpo->lock, flags);

		/* Make sure GPU powered on */
		__sgpu_ifpo_abort_power_on(adev);

		spin_unlock_irqrestore(&ifpo->lock, flags);

		/* Disable power gating to keep CGCG state during GPU idle state */
		WREG32_SOC15(GC, 0, mmRLC_PG_CNTL, 0x0);
	}

	if (pm_rc == 1)
		pm_runtime_put_autosuspend(adev->dev);
}

static void sgpu_ifpo_abort_force_enter(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	u32 gpu_status, timeout = 100;
	bool succeed = true;
	unsigned long flags;

	if (atomic_read(&ifpo->count) > IFPO_COUNT_KERNEL_MASK)
		return;

	/* Wait until IFPO counter gets 0 */
	wait_event(ifpo->wait_force_idle, !atomic_read(&ifpo->count));

	spin_lock_irqsave(&ifpo->lock, flags);

	__sgpu_ifpo_abort_power_off(adev);

	spin_unlock_irqrestore(&ifpo->lock, flags);

	do {
		udelay(10);
		gpu_status = readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET);
	} while (timeout-- && (gpu_status & BG3D_PWRCTL_STATUS_GPU_READY_MASK));

	if (gpu_status & BG3D_PWRCTL_STATUS_GPU_READY_MASK) {
		dev_err(adev->dev,
			"%s: IFPO failed, BG3D_PWRCTL_STATUS(%#010x) BG3D_PWRCTL_CTL2(%#010x)\n",
			__func__, readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET),
			readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_CTL2_OFFSET));
		succeed = false;
	}

	trace_clock_set_rate("GPU Power state", 1, 0);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO FORCE ENTER : count(%#x) succeed(%d)",
		 atomic_read(&ifpo->count), succeed);
}

static void sgpu_ifpo_abort_force_exit(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	unsigned long flags;

	if (atomic_read(&ifpo->count) > IFPO_COUNT_KERNEL_MASK)
		return;

	/* Don't need power on if counter is already 0 */
	if (atomic_read(&ifpo->count) > 0) {
		spin_lock_irqsave(&ifpo->lock, flags);

		__sgpu_ifpo_abort_power_on(adev);

		spin_unlock_irqrestore(&ifpo->lock, flags);
	}

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "IFPO FORCE EXIT : count(%#x)",
			atomic_read(&ifpo->count));
}

static struct sgpu_ifpo_func sgpu_ifpo_abort_func = {
	.enable = sgpu_ifpo_abort_enable,
	.suspend = sgpu_ifpo_abort_suspend,
	.resume = sgpu_ifpo_abort_resume,
	.lock = sgpu_ifpo_abort_lock,
	.unlock = sgpu_ifpo_abort_unlock,
	.reset = sgpu_ifpo_abort_reset,
	.user_disable = sgpu_ifpo_abort_user_disable,
	.force_enter = sgpu_ifpo_abort_force_enter,
	.force_exit = sgpu_ifpo_abort_force_exit,
};

/* IFPO module initialization */

void sgpu_ifpo_init(struct amdgpu_device *adev)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	int ret = 0;

	ret |= of_property_read_u32(adev->pldev->dev.of_node,
					"ifpo_type", &ifpo->type);
	if (ret) {
		DRM_ERROR("cannot find ifpo_type field in dt");
		ifpo->type = IFPO_DISABLED;
	}

	switch (ifpo->type) {
	case IFPO_DISABLED:
		ifpo->func = NULL;
		break;

	case IFPO_ABORT:
		ifpo->func = &sgpu_ifpo_abort_func;
		break;

	case IFPO_HALF_AUTO:
		ifpo->func = &sgpu_ifpo_half_func;
		break;

	case IFPO_FULL_AUTO:
		ifpo->func = &sgpu_ifpo_full_func;
		break;

	default:
		DRM_ERROR("invalid ifpo_type(%u)", ifpo->type);
		ifpo->func = NULL;
		ifpo->type = IFPO_DISABLED;
		break;
	}

	DRM_INFO("%s : IFPO type(%u)", __func__, ifpo->type);

	spin_lock_init(&ifpo->lock);
	atomic_set(&ifpo->count, 0);

	mutex_init(&ifpo->lock_mutex);
	init_waitqueue_head(&ifpo->wait_force_idle);

	ifpo->state = true;
}

void sgpu_ifpo_enable(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->enable)
		adev->ifpo.func->enable(adev);
}

void sgpu_ifpo_suspend(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->suspend)
		adev->ifpo.func->suspend(adev);
}

void sgpu_ifpo_resume(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->resume)
		adev->ifpo.func->resume(adev);
}

void sgpu_ifpo_lock(struct amdgpu_device *adev)
{
	mutex_lock(&adev->ifpo.lock_mutex);

	if (adev->ifpo.func && adev->ifpo.func->lock)
		adev->ifpo.func->lock(adev);

	mutex_unlock(&adev->ifpo.lock_mutex);
}

void sgpu_ifpo_lock_nowait(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->lock)
		adev->ifpo.func->lock(adev);
}

bool sgpu_ifpo_lock_if_active(struct amdgpu_device *adev)
{
	u32 gpu_ready;

	gpu_ready = readl_relaxed(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET) &
		    BG3D_PWRCTL_STATUS_GPU_READY_MASK;
	if (!gpu_ready)
		return false;

	sgpu_ifpo_lock(adev);

	return true;
}

void sgpu_ifpo_unlock(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->unlock)
		adev->ifpo.func->unlock(adev);

	wake_up(&adev->ifpo.wait_force_idle);
}

void sgpu_ifpo_reset(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->reset)
		adev->ifpo.func->reset(adev);
}

static void sgpu_ifpo_disable(struct amdgpu_device *adev, int count, bool disable)
{
	struct sgpu_ifpo *ifpo = &adev->ifpo;

	if (!ifpo->func || !ifpo->func->user_disable)
		return;

	switch (count) {
	case IFPO_COUNT_USER:
	case IFPO_COUNT_DEBUGFS:
	case IFPO_COUNT_SYSFS:
	case IFPO_COUNT_DEVFREQ:
		break;
	default:
		WARN(1, "Invalid request (%#x)\n", count);
		break;
	}

	/* Disable features using IFPO force enter/exit before IFPO disable */
	if (disable && atomic_read(&ifpo->count) <= IFPO_COUNT_KERNEL_MASK)
		sgpu_dgs_disable(adev, DGS_DISABLE_COUNT_IFPO);

	mutex_lock(&ifpo->lock_mutex);
	ifpo->func->user_disable(adev, count, disable);
	mutex_unlock(&ifpo->lock_mutex);

	/* Enable features using IFPO force enter/exit after IFPO enable */
	if (!disable && atomic_read(&ifpo->count) <= IFPO_COUNT_KERNEL_MASK)
		sgpu_dgs_enable(adev, DGS_DISABLE_COUNT_IFPO);
}

void sgpu_ifpo_devfreq_disable(struct amdgpu_device *adev, bool disable)
{
	/*
	 * If runtime PM APIs are called in this function, deadlock condition is made
	 * since this function can be called during device suspending and resuming period.
	 * Skip calling those functions and call IFPO resume function
	 * after devfreq_resume_device() to recover IFPO counter correctly.
	 */
	sgpu_ifpo_disable(adev, IFPO_COUNT_DEVFREQ, disable);
}

void sgpu_ifpo_user_disable(struct amdgpu_device *adev, bool disable)
{
	/*
	 * Make sure the device is not suspending or resuming to prevent IFPO HW counter
	 * from getting broken while restoring IFPO HW counter in sgpu_ifpo_hw_auto_resume()
	 */
	pm_runtime_get_sync(adev->dev);
	sgpu_ifpo_disable(adev, IFPO_COUNT_USER, disable);
	pm_runtime_put_autosuspend(adev->dev);
}

static void sgpu_ifpo_fs_disable(struct amdgpu_device *adev, int count, bool disable)
{
	/*
	 * Make sure the device is not suspending or resuming to prevent IFPO HW counter
	 * from getting broken while restoring IFPO HW counter in sgpu_ifpo_hw_auto_resume()
	 */
	pm_runtime_get_sync(adev->dev);
	sgpu_ifpo_disable(adev, count, disable);
	pm_runtime_put_autosuspend(adev->dev);
}

void sgpu_ifpo_force_enter(struct amdgpu_device *adev)
{
	mutex_lock(&adev->ifpo.lock_mutex);

	if (adev->ifpo.func && adev->ifpo.func->force_enter)
		adev->ifpo.func->force_enter(adev);
}

void sgpu_ifpo_force_exit(struct amdgpu_device *adev)
{
	if (adev->ifpo.func && adev->ifpo.func->force_exit)
		adev->ifpo.func->force_exit(adev);

	mutex_unlock(&adev->ifpo.lock_mutex);
}

#if defined(CONFIG_DEBUG_FS)
static int sgpu_ifpo_debugfs_disable_get(void *data, u64 *val)
{
	struct amdgpu_device *adev = (struct amdgpu_device *)data;

	*val = !!(atomic_read(&adev->ifpo.count) & IFPO_COUNT_DEBUGFS_MASK);

	return 0;
}

static int sgpu_ifpo_debugfs_disable_set(void *data, u64 val)
{
	struct amdgpu_device *adev = (struct amdgpu_device *)data;
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	bool is_disabled = !!(atomic_read(&ifpo->count) & IFPO_COUNT_DEBUGFS_MASK);

	if (val > 1)
		return -EINVAL;

	if (!ifpo->func || !ifpo->func->user_disable)
		return -EINVAL;

	if (is_disabled != val)
		sgpu_ifpo_fs_disable(adev, IFPO_COUNT_DEBUGFS, val);

	return 0;
}

DEFINE_SIMPLE_ATTRIBUTE(sgpu_debugfs_ifpo_disable_fops,
			sgpu_ifpo_debugfs_disable_get,
			sgpu_ifpo_debugfs_disable_set, "%llu\n");

int sgpu_ifpo_debugfs_init(struct drm_minor *minor)
{
	struct drm_device *drm = minor->dev;
	struct amdgpu_device *adev = drm_to_adev(drm);
	struct dentry *ent, *root = minor->debugfs_root;

	ent = debugfs_create_file("ifpo_disable", 0644, root, adev,
				  &sgpu_debugfs_ifpo_disable_fops);
	if (!ent) {
		DRM_ERROR("unable to create ifpo_disable debugfs file\n");
		return -EIO;
	}
	adev->ifpo.debugfs_disable = ent;

	return 0;
}
#else /* CONFIG_DEBUG_FS */
int sgpu_ifpo_debugfs_init(struct drm_minor *minor)
{
	return 0;
}
#endif  /* CONFIG_DEBUG_FS */

static ssize_t sgpu_ifpo_disable_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	struct amdgpu_device *adev = kobj_to_adev(kobj);
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	bool is_disabled = !!(atomic_read(&ifpo->count) & IFPO_COUNT_SYSFS_MASK);
	u32 val;
	int ret;

	if (!ifpo->func || !ifpo->func->user_disable)
		return -EINVAL;

	ret = kstrtou32(buf, 0, &val);
	if (ret)
		return ret;

	if (val > 1)
		return -EINVAL;

	if (is_disabled != val)
		sgpu_ifpo_fs_disable(adev, IFPO_COUNT_SYSFS, val);

	return count;
}

static ssize_t sgpu_ifpo_disable_show(struct kobject *kobj,
					struct kobj_attribute *attr,
					char *buf)
{
	struct amdgpu_device *adev = kobj_to_adev(kobj);
	struct sgpu_ifpo *ifpo = &adev->ifpo;
	ssize_t count = 0;

	count += scnprintf(&buf[count], PAGE_SIZE - count, "%u\n",
				!!(atomic_read(&ifpo->count) &
					IFPO_COUNT_SYSFS_MASK));

	return count;
}
struct kobj_attribute attr_gpu_ifpo_disable = __ATTR_RW_MODE(sgpu_ifpo_disable, 0640);

static ssize_t sgpu_ifpo_state_show(struct kobject *kobj,
					struct kobj_attribute *attr,
					char *buf)
{
	struct amdgpu_device *adev = kobj_to_adev(kobj);
	int ifpo_count = atomic_read(&adev->ifpo.count);
	ssize_t count = 0;

	if (adev->ifpo.type == IFPO_DISABLED) {
		count += scnprintf(&buf[count], PAGE_SIZE - count,
					"IFPO is not supported\n");
		return count;
	}

	if (!(ifpo_count & ~IFPO_COUNT_KERNEL_MASK)) {
		count += scnprintf(&buf[count], PAGE_SIZE - count,
					"IFPO is enabled\n");
		return count;
	}

	count += scnprintf(&buf[count], PAGE_SIZE - count,
				"IFPO is disabled by\n");

	count += scnprintf(&buf[count], PAGE_SIZE - count, "user ioctl   : %u\n",
				(ifpo_count & IFPO_COUNT_USER_MASK)
					>> IFPO_COUNT_USER_SHIFT);

	count += scnprintf(&buf[count], PAGE_SIZE - count, "sysfs node   : %u\n",
				(ifpo_count & IFPO_COUNT_SYSFS_MASK)
					>> IFPO_COUNT_SYSFS_SHIFT);

	count += scnprintf(&buf[count], PAGE_SIZE - count, "debugfs node : %u\n",
				(ifpo_count & IFPO_COUNT_DEBUGFS_MASK)
					>> IFPO_COUNT_DEBUGFS_SHIFT);

	count += scnprintf(&buf[count], PAGE_SIZE - count, "devfreq node : %u\n",
				(ifpo_count & IFPO_COUNT_DEVFREQ_MASK)
					>> IFPO_COUNT_DEVFREQ_SHIFT);

	return count;
}
struct kobj_attribute attr_gpu_ifpo_state = __ATTR_RO_MODE(sgpu_ifpo_state, 0440);
