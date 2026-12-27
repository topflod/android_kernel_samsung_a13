// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_dgs.h
 * @copyright 2025 Samsung Electronics
 */

#ifndef __SGPU_DGS_H__
#define __SGPU_DGS_H__

#define SGPU_DGS_MIN_THRESHOLD_UTIL		40
#define SGPU_DGS_MAX_THRESHOLD_UTIL		90

#define SGPU_DGS_REQUEST			(1 << 0)
#define SGPU_DGS_SWITCH				(1 << 1)

enum sgpu_se_mode {
	SGPU_2SE_MODE = 0,
	SGPU_1SE_MODE,

	SGPU_SE_MODE_LAST
};

enum sgpu_dgs_disable_count {
	DGS_DISABLE_COUNT_SYSFS = 1 << 12,
	DGS_DISABLE_COUNT_COMPUTE = 1 << 16,
	DGS_DISABLE_COUNT_IFPO = 1 << 24,
	DGS_DISABLE_COUNT_PERMANANT = 1 << 28
};

struct sgpu_dgs {
	uint32_t			req_mode;
	uint32_t			last_se_mode;
	atomic_t			disable_depth;
	struct work_struct		dgs_work;
	struct completion		request_done;
	struct completion		switch_done;
	unsigned long			in_switching;
};

bool sgpu_dgs_is_enable(struct amdgpu_device *adev);
int sgpu_dgs_get_se_mode(struct amdgpu_device *adev);
void sgpu_dgs_init(struct amdgpu_device *adev);
void sgpu_dgs_disable(struct amdgpu_device *adev, int reqcnt);
void sgpu_dgs_enable(struct amdgpu_device *adev, int reqcnt);
void sgpu_dgs_resume(struct amdgpu_device *adev);
void sgpu_dgs_suspend(struct amdgpu_device *adev);
bool sgpu_dgs_check_se_mode(struct amdgpu_device *adev, uint32_t next_level);
void sgpu_dgs_trace_se_mode(struct amdgpu_device *adev, bool in_suspend);

#endif /* __SGPU_DGS_H__ */
