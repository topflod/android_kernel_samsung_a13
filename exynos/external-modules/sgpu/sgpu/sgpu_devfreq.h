// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_devfreq.h
 * Copyright (C) 2024 Samsung Electronics
 */

#ifndef _SGPU_DEVFREQ_H_
#define _SGPU_DEVFREQ_H_

#include <linux/devfreq.h>
#include "sgpu_utilization.h"

#define CL_BOOST_DISABLE_SYSFS_SHIFT	0x0
#define CL_BOOST_DISABLE_SYSFS_MASK	(1 << CL_BOOST_DISABLE_SYSFS_SHIFT)
#define CL_BOOST_DISABLE_HINT_SHIFT	0x1
#define CL_BOOST_DISABLE_HINT_MASK	(1 << CL_BOOST_DISABLE_HINT_SHIFT)

#define	CLUSTER_NUM 4

struct cluster_cpu_boost {
	struct freq_qos_request big_freqreq;
};

struct sgpu_cpu_boost_data {
	struct freq_qos_request *qos_req;
	u32 qos_req_num;
	u32 cpu_max_freq[CLUSTER_NUM];
	int gfx_cu_active;
	struct cluster_cpu_boost cluster_boost[CLUSTER_NUM];
};

struct sgpu_devfreq_data {
	struct devfreq			*devfreq;
	struct amdgpu_device		*adev;

	struct notifier_block           nb_trans;

	/* msec */
	unsigned int			valid_time;

	/* current state */
	unsigned long			min_freq;
	unsigned long			max_freq;
	int				current_level;

	u32				gvf_start_level;

	/* cl_boost */
	u32				cl_boost_disable;
	bool				cl_boost_status;

	u32				user_throttle_hint;
	struct work_struct		user_throttle_hint_min_work;
	struct work_struct		user_throttle_hint_max_work;
	bool				user_throttle_hint_need_restore;

#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	int				dm_type;
	unsigned long			old_freq;
#endif /* CONFIG_EXYNOS_ESCA_DVFS_MANAGER */

	/* utilization data */
	struct utilization_data		udata;
	struct sgpu_cpu_boost_data	cpu_boost_data;
};

#ifdef CONFIG_DRM_SGPU_DVFS
void sgpu_devfreq_request_freq(struct amdgpu_device *adev, int dm_type, unsigned long *target_freq);
int sgpu_devfreq_init(struct amdgpu_device *adev);
int sgpu_devfreq_data_init(struct amdgpu_device *adev, struct devfreq *df);
ssize_t sgpu_devfreq_time_in_state_show(struct amdgpu_device *adev, char *buf);
void sgpu_devfreq_time_in_state_update(struct amdgpu_device *adev, uint64_t diff_time);
void sgpu_devfreq_time_in_state_freq_change(struct amdgpu_device *adev);
void sgpu_devfreq_set_cpu_boost(struct sgpu_cpu_boost_data *cdata, bool set_cpu_boost);
void sgpu_devfreq_set_big_cpu_boost(struct amdgpu_device *adev);
void sgpu_devfreq_unset_big_cpu_boost(struct amdgpu_device *adev);
void sgpu_devfreq_set_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv);
void sgpu_devfreq_unset_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv);
void sgpu_devfreq_cpu_boost_work(struct work_struct *work);
void sgpu_devfreq_cpu_unboost_work(struct work_struct *work);
void sgpu_devfreq_close_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv);
#else
#define sgpu_devfreq_request_freq(adev, dm_type, target_freq)	do { } while (0)
#define sgpu_devfreq_init(adev)					(0)
#define sgpu_devfreq_data_init(adev, df)			(0)
#define sgpu_devfreq_data_deinit(df)				do { } while (0)
#define sgpu_devfreq_time_in_state_show(adev, buf)		(0)
#define sgpu_devfreq_time_in_state_update(adev, diff_time)	do { } while (0)
#define sgpu_devfreq_time_in_state_freq_change(adev)		do { } while (0)
#define sgpu_devfreq_set_big_cpu_boost(adev)		do { } while (0)
#define sgpu_devfreq_unset_big_cpu_boost(adev)		do { } while (0)
#define sgpu_devfreq_set_shader_cpu_boost(adev, fpriv)		do { } while (0)
#define sgpu_devfreq_unset_shader_cpu_boost(adev, fpriv)	do { } while (0)
#define sgpu_devfreq_cpu_boost_work(work)			do { } while (0)
#define sgpu_devfreq_cpu_unboost_work(work)			do { } while (0)
#define sgpu_devfreq_close_shader_cpu_boost(adev, fpriv)	do { } while (0)
#endif /* CONFIG_DRM_SGPU_DVFS */

#if IS_ENABLED(CONFIG_GPU_VERSION_M4) && IS_ENABLED(CONFIG_DRM_SGPU_DVFS)
void sgpu_devfreq_swat_init(struct amdgpu_device *adev);
void sgpu_devfreq_swat_enable(struct amdgpu_device *adev);
void sgpu_devfreq_swat_disable(struct amdgpu_device *adev);
#else
#define sgpu_devfreq_swat_init(adev)				do { } while (0)
#define sgpu_devfreq_swat_enable(adev)				do { } while (0)
#define sgpu_devfreq_swat_disable(adev)				do { } while (0)
#endif /* CONFIG_GPU_VERSION_M4 && CONFIG_DRM_SGPU_DVFS */

#endif /* _SGPU_DEVFREQ_H_ */
