/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
/*
 * Copyright (c) 2023 Samsung Electronics Co., Ltd.
 *            http://www.samsung.com
 *
 * This program is free software and is provided to you under the terms of the
 * GNU General Public License version 2 as published by the Free Software
 * Foundation, and any use by you of this program is subject to the terms
 * of such GNU license.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, you can access it online at
 * http://www.gnu.org/licenses/gpl-2.0.html.
 */
#ifndef __SGPU_DEBUG_H__
#define __SGPU_DEBUG_H__

#include "amdgpu_ring.h"

struct amdgpu_device;
struct amdgpu_ring;
struct amdgpu_job;

#if IS_ENABLED(CONFIG_EXYNOS_S2MPU)
#include <soc/samsung/exynos/exynos-s2mpu.h>
#define NR_SGPU_S2MPU_SUBSYS 2
#endif

#define SGPU_JOB_HISTORY_MAX 8

struct sgpu_job_history_entry {
	pid_t pid;
	pid_t tgid;
	u64 sync_seq;
	u64 ctx_seq;
	u64 handle;
	atomic_t fence_seq_no;
	bool is_start;
	int error;
	uint32_t last_seq;
	ktime_t timestamp;
	ktime_t execution_time;
};

struct sgpu_job_history {
	atomic_t count;
	struct sgpu_job_history_entry entry[SGPU_JOB_HISTORY_MAX];
};

struct sgpu_debug {
	bool pagefault_to_panic;
	bool gfx_jobtimeout_to_panic;
	bool comp_jobtimeout_to_panic;
	bool hang_detection_to_panic;

#ifdef CONFIG_DEBUG_FS
	struct dentry			*debugfs_gfx_jobtimeout_to_panic;
	struct dentry			*debugfs_comp_jobtimeout_to_panic;
	struct dentry			*debugfs_pagefault_to_panic;
	struct dentry			*debugfs_hang_detection_to_panic;
#endif

#if IS_ENABLED(CONFIG_EXYNOS_S2MPU)
	struct s2mpu_notifier_block s2mpu_nb[NR_SGPU_S2MPU_SUBSYS];
#endif
};

#ifdef CONFIG_DRM_SGPU_EXYNOS
void sgpu_debug_init(struct amdgpu_device *adev);
void sgpu_debug_snapshot_expire_watchdog(struct amdgpu_device *adev, const char *msg);
bool sgpu_jobtimeout_to_panic_check(struct amdgpu_device *adev, int ring_type);
void sgpu_add_job_history(struct amdgpu_ring *ring, struct amdgpu_job *job,
			  struct dma_fence *fence);
void sgpu_job_dump(struct amdgpu_device *adev);
void sgpu_debug_print_gpu_status(struct amdgpu_device *adev);
#else
#define sgpu_debug_init(adev) do { } while (0)
#define sgpu_debug_snapshot_expire_watchdog(adev, msg) do { } while (0)
#define sgpu_jobtimeout_to_panic_check(adev, ring_type) (0)
#define sgpu_add_job_history(ring, job, fence) do { } while (0)
#define sgpu_job_dump(adev) do { } while (0)
#define sgpu_debug_print_gpu_status(adev) do { } while (0)
#endif

#endif /* __SGPU_DEBUG_H__ */
