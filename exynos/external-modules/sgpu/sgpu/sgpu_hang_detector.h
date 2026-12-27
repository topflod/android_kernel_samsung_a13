// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_hang_detector.h
 * @copyright 2025 Samsung Electronics
 */

#ifndef __SGPU_HANG_DETECTOR_H__
#define __SGPU_HANG_DETECTOR_H__

int sgpu_hang_detector_init(struct amdgpu_device *adev);
void sgpu_hang_detector_suspend(struct amdgpu_device *adev);
void sgpu_hang_detector_resume(struct amdgpu_device *adev);
void sgpu_hang_detector_get_irq(struct amdgpu_device *adev);
void sgpu_hang_detector_cancel_work(struct amdgpu_device *adev);
void sgpu_hang_detector_set_syndrome_masking(struct amdgpu_device *adev);

#endif /* __SGPU_HANG_DETECTOR_H__ */
