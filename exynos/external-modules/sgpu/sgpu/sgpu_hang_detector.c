// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_hang_detector.c
 * @copyright 2025 Samsung Electronics
 */

#include <linux/pm_runtime.h>
#include <soc/samsung/exynos-smc.h>
#include "amdgpu.h"

static inline bool sgpu_hang_detector_is_enable(struct amdgpu_device *adev)
{
	return sgpu_hang_detector &&
		((AMDGPU_IS_MGFX4_EVT1(adev->grbm_chip_rev)) ||
		(MGFX_GEN(adev->grbm_chip_rev) > AMDGPU_MGFX4));
}

static void sgpu_hang_detector_recovery(struct work_struct *work)
{
	struct delayed_work *dw = container_of(work, struct delayed_work, work);
	struct amdgpu_device *adev = container_of(dw, struct amdgpu_device, hang_detector_work);

	if (!mutex_trylock(&adev->recovery_mutex)) {
		DRM_ERROR("SGPU is already in recovery");
		return;
	}

	if (adev->runpm) {
		if (pm_runtime_get_sync(adev->ddev.dev) < 0)
			goto pm_put;
	}

	/* sgpu_gvf thread gets unparked in amdgpu_device_resume() */
	sgpu_gvf_suspend(adev);

	sgpu_dgs_suspend(adev);

	sgpu_ifpo_lock(adev);

	amdgpu_cancel_all_tdr(adev);

	if (adev->sgpu_debug.hang_detection_to_panic)
		sgpu_debug_snapshot_expire_watchdog(adev, "GPU Hang detection irq occur");

	adev->job_hang = true;
	amdgpu_device_gpu_recover(adev, NULL);
	adev->job_hang = false;

	sgpu_ifpo_unlock(adev);

	sgpu_dgs_resume(adev);

	sgpu_gvf_resume(adev);
pm_put:
	if (adev->runpm)
		pm_runtime_put_autosuspend(adev->ddev.dev);

	mutex_unlock(&adev->recovery_mutex);
}

static void sgpu_hang_detector_set_enable(struct amdgpu_device *adev, bool enable)
{
	if (adev->gfx.funcs->hang_detect_set_enable)
		adev->gfx.funcs->hang_detect_set_enable(adev, enable);
}

static void sgpu_hang_detector_set_irq_enable(struct amdgpu_device *adev, bool enable)
{
	if (adev->gfx.funcs->hang_detect_set_irq_enable)
		adev->gfx.funcs->hang_detect_set_irq_enable(adev, enable);
}

static void sgpu_hang_detector_set_timeout(struct amdgpu_device *adev, unsigned long timeout)
{
	if (adev->gfx.funcs->hang_detect_set_timeout)
		adev->gfx.funcs->hang_detect_set_timeout(adev, timeout);
}

static void sgpu_hang_detector_set_masking(struct amdgpu_device *adev)
{
	if (adev->gfx.funcs->hang_detect_set_masking)
		adev->gfx.funcs->hang_detect_set_masking(adev);
}

static bool sgpu_hang_detector_check_status(struct amdgpu_device *adev)
{
	bool r = true;

	if (adev->gfx.funcs->hang_detect_check_status)
		r = adev->gfx.funcs->hang_detect_check_status(adev);

	return r;
}

static void sgpu_hang_detector_show_syndrome_status(struct amdgpu_device *adev)
{
	if (adev->gfx.funcs->hang_detect_show_syndrome_status)
		adev->gfx.funcs->hang_detect_show_syndrome_status(adev);
}

static int sgpu_hang_detector_set_pwrctl_irq(struct amdgpu_device *adev, bool enable)
{
	int r = 0;

	r = exynos_smc(0x82000520, 0x10001, enable, 0);
	if (r)
		DRM_ERROR("Failed to set PWRCTL INTR (%#x)", r);

	return r;
}

static void sgpu_hang_detector_clear_pwrctl_irq(struct amdgpu_device *adev)
{
	uint32_t data = 0;

	if (!sgpu_hang_detector_is_enable(adev))
		return;

	data = readl(adev->pm.pmu_mmio + BG3D_PWRCTL_INTR_CTL_OFFSET);
	data &= ~BG3D_PWRCTL_INTR_CTL_SAJC_ERR_MASK;
	writel(data, adev->pm.pmu_mmio + BG3D_PWRCTL_INTR_CTL_OFFSET);
}

static irqreturn_t sgpu_hang_detector_irq_handler(int irq, void *arg)
{
	struct delayed_work *work = (struct delayed_work *) arg;
	struct amdgpu_device *adev = container_of(work, struct amdgpu_device, hang_detector_work);
	uint32_t data = 0;
	bool hang;

	if (!sgpu_hang_detector_is_enable(adev) || adev->in_runpm)
		return IRQ_HANDLED;

	if (adev->runpm) {
		if (pm_runtime_get_if_active(adev_to_drm(adev)->dev) <= 0) {
			DRM_INFO("Skip PWRCTL(hang detect) interrupt handler\n");
			return IRQ_HANDLED;
		}
	}

	/* disable irq for hang detection */
	sgpu_hang_detector_set_pwrctl_irq(adev, false);
	sgpu_hang_detector_set_irq_enable(adev, false);

	/* read and check which block raised hang detection irq */
	data = readl(adev->pm.pmu_mmio + BG3D_PWRCTL_INTR_CTL_OFFSET);
	data &= BG3D_PWRCTL_INTR_CTL_SAJC_ERR_MASK;
	data >>= BG3D_PWRCTL_INTR_CTL_SAJC_ERR__SHIFT;
	DRM_ERROR("PWRCTL(hang detect) interrupt occurred. SAJC_ERR(0x%x)\n", data);

	hang = sgpu_hang_detector_check_status(adev);
	if (!hang) {
		sgpu_hang_detector_show_syndrome_status(adev);
		sgpu_debug_snapshot_expire_watchdog(adev, "GPU Syndrome detected");
	}

	if (adev->runpm)
		pm_runtime_put_autosuspend(adev_to_drm(adev)->dev);

	/* gpu recovery */
	queue_delayed_work(system_wq, &adev->hang_detector_work, 0);

	return IRQ_HANDLED;
}

int sgpu_hang_detector_init(struct amdgpu_device *adev)
{
	int ret = 0;

	if (!sgpu_hang_detector_is_enable(adev))
		return ret;

	INIT_DELAYED_WORK(&adev->hang_detector_work, sgpu_hang_detector_recovery);

	/* disable irq for hang detection */
	sgpu_hang_detector_set_enable(adev, false);

	/* request IRQ handler for hang deteiction */
	ret = devm_request_irq(adev->dev, adev->pwrctl_irq,
			       sgpu_hang_detector_irq_handler,
			       IRQF_SHARED,
			       dev_name(adev->dev),
			       &adev->hang_detector_work);
	if (ret)
		DRM_ERROR("Failed to request IRQ handler for PWRCTL(hang detect)(%d)\n",
			  adev->pwrctl_irq);

	return ret;
}

void sgpu_hang_detector_get_irq(struct amdgpu_device *adev)
{
	int irq_num;

	irq_num = fwnode_irq_get_byname(dev_fwnode(&adev->pldev->dev), "PWRCTL");
	if (irq_num < 0) {
		/* If there's no PWRCTL info in device tree,
		 * disable hang detection feature
		 */
		sgpu_hang_detector = false;
	} else {
		adev->pwrctl_irq = irq_num;
	}
}

void sgpu_hang_detector_cancel_work(struct amdgpu_device *adev)
{
	if (!sgpu_hang_detector_is_enable(adev))
		return;

	cancel_delayed_work_sync(&adev->hang_detector_work);
}

void sgpu_hang_detector_suspend(struct amdgpu_device *adev)
{
	if (!sgpu_hang_detector_is_enable(adev))
		return;

	sgpu_hang_detector_set_pwrctl_irq(adev, false);
}

void sgpu_hang_detector_resume(struct amdgpu_device *adev)
{
	if (!sgpu_hang_detector_is_enable(adev))
		return;

	sgpu_hang_detector_set_enable(adev, false);

	sgpu_hang_detector_set_masking(adev);

	sgpu_hang_detector_clear_pwrctl_irq(adev);

	sgpu_hang_detector_set_pwrctl_irq(adev, true);

	sgpu_hang_detector_set_timeout(adev, sgpu_hang_detector_timeout_count);

	sgpu_hang_detector_set_enable(adev, true);
}

void sgpu_hang_detector_set_syndrome_masking(struct amdgpu_device *adev)
{
	if (!sgpu_hang_detector_is_enable(adev))
		return;

	if (adev->gfx.funcs->hang_detect_set_syndrome_masking)
		adev->gfx.funcs->hang_detect_set_syndrome_masking(adev);
}
