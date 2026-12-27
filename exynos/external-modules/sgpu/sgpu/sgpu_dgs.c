// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_dgs.c
 * @copyright 2025 Samsung Electronics
 */

#include "amdgpu.h"
#include "sgpu_devfreq.h"
#include "sgpu_governor.h"

#include <linux/pm_runtime.h>
#include <trace/events/power.h>
#define CREATE_TRACE_POINTS

#if IS_ENABLED(CONFIG_EXYNOS_PROFILER_GPU)
#include <soc/samsung/profiler/exynos-profiler-extif.h>
#endif /* CONFIG_EXYNOS_PROFILER_GPU */

bool sgpu_dgs_is_enable(struct amdgpu_device *adev)
{
	return sgpu_dgs && (MGFX_GEN(adev->grbm_chip_rev) >= AMDGPU_MGFX4) &&
	       (adev->gfx.config.max_shader_engines > 1);
}

int sgpu_dgs_get_se_mode(struct amdgpu_device *adev)
{
	return (readl(adev->pm.pmu_mmio + BG3D_PWRCTL_STATUS_OFFSET) &
		BG3D_PWRCTL_STATUS_GPUSEMODE_VALUE_MASK) >>
		BG3D_PWRCTL_STATUS_GPUSEMODE_VALUE__SHIFT;
}

static int sgpu_dgs_fence_wait_empty(struct amdgpu_ring *ring)
{
	const int step_timeout = 100;
	struct amdgpu_device *adev = ring->adev;
	struct dma_fence *fence, **ptr;
	uint32_t sync_seq = READ_ONCE(ring->fence_drv.sync_seq);
	uint32_t last_seq = atomic_read(&ring->fence_drv.last_seq);
	int timeout;
	int r = 0;

	if (!sync_seq || sync_seq == last_seq)
		return 0;

	ptr = &ring->fence_drv.fences[sync_seq & ring->fence_drv.num_fences_mask];
	rcu_read_lock();
	fence = rcu_dereference(*ptr);
	if (!fence || !dma_fence_get_rcu(fence)) {
		rcu_read_unlock();
		return 0;
	}
	rcu_read_unlock();

	timeout = jiffies_to_msecs(ring->sched.timeout * (sync_seq - last_seq));

	do {
		if (mutex_is_locked(&adev->recovery_mutex)) {
			dev_info(adev->dev, "DGS - Skip fence wait as recovery is in progress [%s]",
				 ring->name);
			r = -EBUSY;
			goto skip_wait;
		}

		r = dma_fence_wait_timeout(fence, false, msecs_to_jiffies(step_timeout));
		timeout -= step_timeout;
	} while (r == 0 && timeout > 0);

	if (timeout <= 0 || r <= 0) {
		SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - failed to wait fences in %s, r(%d)",
			 ring->name, r);

		dev_err(adev->dev, "%s:DGS - failed to wait fences in %s, r(%d)\n",
			__func__, ring->name, r);

		r = -EBUSY;
	}

skip_wait:
	dma_fence_put(fence);

	return r;
}

static void sgpu_dgs_switch_se_mode(struct amdgpu_device *adev)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int i, r;

	if (sgpu_dgs_get_se_mode(adev) == dgs->req_mode) {
		dgs->in_switching &= ~(SGPU_DGS_REQUEST | SGPU_DGS_SWITCH);
		return;
	}

	mutex_lock(&adev->in_gpu_reset_lock);
	reinit_completion(&dgs->switch_done);

	for (i = 0; i < adev->num_rings; ++i) {
		struct amdgpu_ring *ring = adev->rings[i];

		if (!ring || !drm_sched_wqueue_ready(&ring->sched))
			continue;

		drm_sched_wqueue_stop(&ring->sched);

		r = sgpu_dgs_fence_wait_empty(ring);
		if (r < 0)
			goto skip_idle;
	}

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - Stop drm schedulers wqueue");

	sgpu_ifpo_force_enter(adev);

	dgs->in_switching |= SGPU_DGS_SWITCH;

	sgpu_ifpo_force_exit(adev);

	for (i = 0; i < adev->num_rings; ++i) {
		struct amdgpu_ring *ring = adev->rings[i];

		if (!ring || !drm_sched_wqueue_ready(&ring->sched))
			continue;

		drm_sched_wqueue_start(&ring->sched);
	}

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - Start drm schedulers wqueue");

	complete_all(&dgs->switch_done);
	mutex_unlock(&adev->in_gpu_reset_lock);

	return;
skip_idle:
	for (; i >= 0; i--) {
		struct amdgpu_ring *ring = adev->rings[i];

		if (!ring || !drm_sched_wqueue_ready(&ring->sched))
			continue;

		drm_sched_wqueue_start(&ring->sched);
	}

	dgs->in_switching &= ~(SGPU_DGS_REQUEST | SGPU_DGS_SWITCH);

	complete_all(&dgs->switch_done);
	mutex_unlock(&adev->in_gpu_reset_lock);
}

static void sgpu_dgs_request_se_mode(struct amdgpu_device *adev, uint32_t req_mode, bool nowait)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int pm_rc;

	pm_rc = pm_runtime_get_if_active(adev->dev);
	if (pm_rc <= 0)
		return;

	sgpu_bg3d_pwrctl_ctl2_write(adev, BG3D_PWRCTL_CTL2_GPUSEMODE__MASK,
				    (req_mode << BG3D_PWRCTL_CTL2_GPUSEMODE__SHIFT));

	dgs->req_mode = req_mode;

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - request_se_mode(%d) immediate(%d)",
		 dgs->req_mode, nowait);

	if (req_mode == SGPU_1SE_MODE)
		goto out;

	dgs->in_switching |= SGPU_DGS_REQUEST;

	if (nowait)
		sgpu_dgs_switch_se_mode(adev);
	else {
		/* Keep GPU power until the work is done */
		schedule_work(&dgs->dgs_work);
		return;
	}
out:
	if (pm_rc == 1)
		pm_runtime_put_autosuspend(adev->dev);
}

static void sgpu_dgs_check_abnormal_se_mode(struct amdgpu_device *adev, u32 cur_freq)
{
	struct devfreq *df = adev->devfreq;
	struct sgpu_devfreq_data *df_data = df->last_status.private_data;
	uint32_t min_level = df->profile->max_state - 1;
	uint64_t min_freq_table = df->profile->freq_table[min_level];
	uint64_t maxlock_freq = df_data->max_freq;
	uint64_t minlock_freq = df_data->min_freq;
	uint32_t last_util = df_data->udata.last_util;
	struct sgpu_dgs *dgs = &adev->dgs;
	uint32_t se_mode = SGPU_SE_MODE_LAST;
	bool require_2se = false;
	int pm_rc;

	pm_rc = pm_runtime_get_if_active(adev->dev);
	if (pm_rc <= 0)
		return;

	se_mode = sgpu_dgs_get_se_mode(adev);
	require_2se = (cur_freq > min_freq_table ||
		       (cur_freq == min_freq_table && last_util > SGPU_DGS_MAX_THRESHOLD_UTIL));

	if (require_2se && se_mode == SGPU_1SE_MODE && !dgs->in_switching) {
		dev_info(adev->dev, "[DGS] SE mode monitoring, freq:%uMHz(%llu/%llu) util(%3u) "
			 "req_se(%d) hw_se(%d) disable_depth(%#x)\n",
			 cur_freq / HZ_PER_KHZ, maxlock_freq / HZ_PER_KHZ,
			 minlock_freq / HZ_PER_KHZ, last_util, dgs->req_mode, se_mode,
			 atomic_read(&dgs->disable_depth));
	}

	if (pm_rc == 1)
		pm_runtime_put_autosuspend(adev->dev);
}

bool sgpu_dgs_check_se_mode(struct amdgpu_device *adev, uint32_t next_level)
{
	struct devfreq *df = adev->devfreq;
	struct sgpu_devfreq_data *df_data = df->last_status.private_data;
	uint32_t min_level = df->profile->max_state - 1;
	uint64_t min_freq_table = df->profile->freq_table[min_level];
	uint64_t minlock_freq = df_data->min_freq;
	uint32_t last_util = df_data->udata.last_util;
	struct sgpu_dgs *dgs = &adev->dgs;
	u32 request_mode = dgs->req_mode;
	bool need_freq_change = true;

	if (!sgpu_dgs_is_enable(adev))
		return need_freq_change;

	reinit_completion(&dgs->request_done);

	if (atomic_read(&dgs->disable_depth))
		goto out;

	/*
	 * If min_lock is set higher than fmin, always need freq change.
	 * and when trying to change a frequency one step higher than fmin,
	 * if it is in 1SE mode at that time, switch to 2SE mode first and skip freq change.
	 */
	if (!(minlock_freq > min_freq_table) &&
	    (next_level == (min_level - 1) && dgs->req_mode == SGPU_1SE_MODE))
		need_freq_change = false;

	if (next_level == min_level && last_util <= SGPU_DGS_MIN_THRESHOLD_UTIL)
		request_mode = SGPU_1SE_MODE;
	else if (next_level < min_level || last_util > SGPU_DGS_MAX_THRESHOLD_UTIL)
		request_mode = SGPU_2SE_MODE;

	if (dgs->req_mode == request_mode)
		goto out;

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER,
		 "DGS - governor next_freq(%u) util(%u) request(%d)",
		 df->profile->freq_table[next_level], last_util, request_mode);

	sgpu_dgs_request_se_mode(adev, request_mode, false);
out:
	complete_all(&dgs->request_done);

	sgpu_dgs_check_abnormal_se_mode(adev, df->profile->freq_table[df_data->current_level]);

	return need_freq_change;
}

static void sgpu_dgs_switch_se_mode_work_func(struct work_struct *work)
{
	struct amdgpu_device *adev = container_of(work, struct amdgpu_device, dgs.dgs_work);

	sgpu_dgs_switch_se_mode(adev);

	if (adev->runpm)
		pm_runtime_put_autosuspend(adev->dev);
}

void sgpu_dgs_init(struct amdgpu_device *adev)
{
	struct sgpu_dgs *dgs = &adev->dgs;

	if (!sgpu_dgs_is_enable(adev))
		return;

	dgs->req_mode = SGPU_2SE_MODE;
	dgs->last_se_mode = SGPU_SE_MODE_LAST;
	dgs->in_switching = 0;

	atomic_set(&dgs->disable_depth, 0);

	init_completion(&dgs->request_done);
	complete_all(&dgs->request_done);

	init_completion(&dgs->switch_done);
	complete_all(&dgs->switch_done);

	INIT_WORK(&dgs->dgs_work, sgpu_dgs_switch_se_mode_work_func);
}

void sgpu_dgs_disable(struct amdgpu_device *adev, int reqcnt)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int count;

	if (!sgpu_dgs_is_enable(adev))
		return;

	count = atomic_add_return(reqcnt, &dgs->disable_depth);

	wait_for_completion(&dgs->request_done);
	flush_work(&dgs->dgs_work);
	wait_for_completion(&dgs->switch_done);

	dgs->req_mode = SGPU_2SE_MODE;

	sgpu_dgs_request_se_mode(adev, SGPU_2SE_MODE, true);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - disabled: disable_depth(%#x)", count);
}

void sgpu_dgs_enable(struct amdgpu_device *adev, int reqcnt)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int count;

	if (!sgpu_dgs_is_enable(adev))
		return;

	count = atomic_sub_return(reqcnt, &dgs->disable_depth);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - enabled: disable_depth(%#x)", count);
}

void sgpu_dgs_suspend(struct amdgpu_device *adev)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int count;

	if (!sgpu_dgs_is_enable(adev))
		return;

	count = atomic_inc_return(&dgs->disable_depth);

	wait_for_completion(&dgs->request_done);
	flush_work(&dgs->dgs_work);
	wait_for_completion(&dgs->switch_done);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - suspend: disable_depth(%#x)", count);
}

void sgpu_dgs_resume(struct amdgpu_device *adev)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	int count;

	if (!sgpu_dgs_is_enable(adev))
		return;

	count = atomic_dec_return(&dgs->disable_depth);
	if (!count)
		dgs->req_mode = sgpu_dgs_get_se_mode(adev);

	SGPU_LOG(adev, DMSG_INFO, DMSG_POWER, "DGS - resume: disable_depth(%#x)", count);
}

void sgpu_dgs_trace_se_mode(struct amdgpu_device *adev, bool in_suspend)
{
	struct sgpu_dgs *dgs = &adev->dgs;
	uint32_t se_mode = SGPU_SE_MODE_LAST;

	if (!sgpu_dgs_is_enable(adev))
		return;

	if (in_suspend) {
		trace_clock_set_rate("GPU SE state", 0, 0);
		dgs->last_se_mode = SGPU_SE_MODE_LAST;
	} else {
		se_mode = sgpu_dgs_get_se_mode(adev);
		if (dgs->last_se_mode != se_mode) {
#if IS_ENABLED(CONFIG_EXYNOS_PROFILER_GPU)
			sgpu_profiler_update_dgs(se_mode);
#endif
			trace_clock_set_rate("GPU SE state", se_mode == SGPU_2SE_MODE ? 2 : 1, 0);
			dgs->last_se_mode = se_mode;
		}

		if ((dgs->in_switching & (SGPU_DGS_REQUEST | SGPU_DGS_SWITCH)) ==
		    (SGPU_DGS_REQUEST | SGPU_DGS_SWITCH)) {
			dgs->in_switching &= ~(SGPU_DGS_REQUEST | SGPU_DGS_SWITCH);
		}
	}
}
