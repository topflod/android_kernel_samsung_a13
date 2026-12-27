// SPDX-License-Identifier: GPL-2.0
/*
 * @file sgpu_devfreq.c
 *
 * Copyright (c) 2019 Samsung Electronics Co., Ltd.
 *              http://www.samsung.com
 *
 * @brief Contains the implementaton of main devfreq handler.
 *  Devfreq handler manages devfreq feature.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published
 * by the Free Software Foundation, either version 2 of the License,
 * or (at your option) any later version.
 */
#include <linux/cpufreq.h>
#include <linux/pm_qos.h>
#include <linux/devfreq.h>
#include <soc/samsung/freq-qos-tracer.h>

#include "amdgpu.h"
#include "sgpu_governor.h"
#include "sgpu_user_interface.h"
#include "sgpu_utilization.h"
#include "amdgpu_trace.h"
#include "sgpu_power_trace.h"
#include "sgpu_devfreq.h"

#ifdef CONFIG_DRM_SGPU_EXYNOS
#if IS_ENABLED(CONFIG_CAL_IF)
#include <soc/samsung/cal-if.h>
#endif /* CONFIG_CAL_IF */
#include "exynos_gpu_interface.h"

#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
#include <soc/samsung/exynos-dm.h>
#endif /* CONFIG_EXYNOS_ESCA_DVFS_MANAGER */
#endif /* CONFIG_DRM_SGPU_EXYNOS */
#include "nv.h"

#include "soc15_common.h"
#include "gc/gc_10_4_0_offset.h"

#ifdef CONFIG_GPU_VERSION_M4
#define IFPO_DISABLE_VOLT			720000
static bool ifpo_disable;

static void sgpu_devfreq_check_ifpo_disable(struct amdgpu_device *adev, unsigned long target_freq)
{
	struct devfreq *df = adev->devfreq;
	int cur_volt, target_volt;

	cur_volt = gpu_dvfs_get_voltage(df->previous_freq);
	target_volt = gpu_dvfs_get_voltage(target_freq);

	if (target_volt > IFPO_DISABLE_VOLT) {
		if (ifpo_disable == false) {
			sgpu_ifpo_devfreq_disable(adev, true);
			ifpo_disable = true;
		}
	} else if (cur_volt <= IFPO_DISABLE_VOLT && ifpo_disable == true) {
		sgpu_ifpo_devfreq_disable(adev, false);
		ifpo_disable = false;
	}
}

void sgpu_devfreq_swat_init(struct amdgpu_device *adev)
{
	/* SWAT enable */
	WREG32_SOC15(GC, 0, mmRLC_HW_DVFS_CTL, 0x1);
}

void sgpu_devfreq_swat_enable(struct amdgpu_device *adev)
{
	/* SWAT activate */
	writel(0x1, adev->pm.pmu_mmio + 0x58);
}

void sgpu_devfreq_swat_disable(struct amdgpu_device *adev)
{
	int timeout = 100;

	/* SWAT de-activate */
	writel(0x0, adev->pm.pmu_mmio + 0x58);

	/* Polling busy bit (BG3D_DVFS_CTL[12]) */
	while (readl(adev->pm.pmu_mmio + 0x58) & 0x1000) {
		if (!timeout) {
			DRM_ERROR("Failed to swat disable");
			break;
		}

		udelay(1);
		timeout--;
	}
}

#else
#define sgpu_devfreq_check_ifpo_disable(adev, target_freq) do { } while (0)
#endif /* CONFIG_GPU_VERSION_M4 */

static void sgpu_devfreq_set_didt_edc(struct amdgpu_device *adev, unsigned long freq)
{
	struct sgpu_didt_edc *didt = &adev->didt_edc;

	if (!didt->enable)
		return;

	if (amdgpu_in_reset(adev) || atomic_read(&adev->ifpo.count) == 0) {
		SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "Defer didt/edc setting");
		return;
	}

	sgpu_ifpo_lock(adev);
	vangogh_lite_set_didt_edc(adev, freq);
	sgpu_ifpo_unlock(adev);
}

void sgpu_devfreq_request_freq(struct amdgpu_device *adev, int dm_type,
						unsigned long *target_freq)
{
#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	DM_CALL(dm_type, target_freq);
#elif IS_ENABLED(CONFIG_CAL_IF)
	cal_dfs_set_rate(adev->cal_id, *target_freq);
#endif
}

static int sgpu_devfreq_target(struct device *dev, unsigned long *target_freq, u32 flags)
{
	struct drm_device *ddev = dev_get_drvdata(dev);
	struct amdgpu_device *adev = drm_to_adev(ddev);
	struct devfreq *df = adev->devfreq;
	struct sgpu_devfreq_data *data = df->last_status.private_data;
	unsigned long cur_freq, qos_min_freq, qos_max_freq;
	unsigned long request_freq = *target_freq;
	int i;
	struct dev_pm_opp *target_opp;

	if (df->profile->get_cur_freq)
		df->profile->get_cur_freq(df->dev.parent, &cur_freq);
	else
		cur_freq = df->previous_freq;
	qos_min_freq = dev_pm_qos_read_value(dev, DEV_PM_QOS_MIN_FREQUENCY);
	qos_max_freq = dev_pm_qos_read_value(dev, DEV_PM_QOS_MAX_FREQUENCY);
	if (qos_min_freq >= qos_max_freq)
		flags |= DEVFREQ_FLAG_LEAST_UPPER_BOUND;

	if (data->gvf_start_level < df->profile->max_state &&
		df->profile->freq_table[data->gvf_start_level] >= *target_freq)
		request_freq = sgpu_gvf_get_run_freq(adev);
	else {
		target_opp = devfreq_recommended_opp(dev, target_freq, flags);
		if (IS_ERR(target_opp)) {
			dev_err(dev, "target_freq: not found valid OPP table\n");
			return PTR_ERR(target_opp);
		}
		dev_pm_opp_put(target_opp);
	}
	trace_gpu_frequency(0, cur_freq);

	if (cur_freq == *target_freq)
		return 0;

	/* in suspend or power_off*/
	if (atomic_read(&df->suspend_count) > 0) {
		*target_freq = df->previous_freq;
		return 0;
	}

	sgpu_devfreq_check_ifpo_disable(adev, request_freq);

	sgpu_devfreq_swat_disable(adev);

	sgpu_devfreq_request_freq(adev, data->dm_type, &request_freq);

	sgpu_devfreq_swat_enable(adev);

	for (i = 0; i < df->profile->max_state; i++) {
		if (df->profile->freq_table[i] == request_freq)
			data->current_level = i;
	}

	sgpu_devfreq_set_didt_edc(adev, request_freq);

	trace_sgpu_devfreq_set_target(cur_freq, request_freq);

	/* Always update cur_freq if it's GVF level */
	if (data->gvf_start_level < df->profile->max_state &&
		df->profile->freq_table[data->gvf_start_level] >= *target_freq) {
		if (*target_freq >= df->profile->freq_table[df->profile->max_state -1])
			data->old_freq = *target_freq;
		else
			data->old_freq = df->profile->freq_table[df->profile->max_state -1];
	}

	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "set_freq:%8lu", request_freq);

	return 0;
}

#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
int sgpu_dm_freq_scaler(int dm_type, void *devdata, u32 target_freq, unsigned int relation)
{
	struct sgpu_devfreq_data *data = devdata;
	struct devfreq *df = data->devfreq;
	struct amdgpu_device *adev = data->adev;
	int i;

	if (!df || !df->profile)
		return 0;

	for (i = 0; i < df->profile->max_state; i++) {
		if (df->profile->freq_table[i] == target_freq)
			data->current_level = i;
	}

	data->old_freq = target_freq;

	trace_gpu_frequency(0, target_freq);
	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "noti_freq:%u", target_freq);
	return 0;
}
#endif /* CONFIG_EXYNOS_ESCA_DVFS_MANAGER */

static int sgpu_devfreq_status(struct device *dev, struct devfreq_dev_status *stat)
{
	struct drm_device *ddev = dev_get_drvdata(dev);
	struct amdgpu_device *adev = drm_to_adev(ddev);

	stat->current_frequency = adev->devfreq->previous_freq;
	return sgpu_utilization_capture(stat);
}

static int sgpu_devfreq_cur_freq(struct device *dev, unsigned long *freq)
{
	struct drm_device *ddev = dev_get_drvdata(dev);
	struct amdgpu_device *adev = drm_to_adev(ddev);
	struct devfreq *df = adev->devfreq;
#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	struct sgpu_devfreq_data *df_data = df->last_status.private_data;
#endif /* CONFIG_EXYNOS_ESCA_DVFS_MANAGER */

	if (atomic_read(&df->suspend_count) > 0) {
		*freq = 0;
		return 0;
	}

#ifdef CONFIG_DRM_SGPU_EXYNOS
#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	*freq = df_data->old_freq;
#elif IS_ENABLED(CONFIG_CAL_IF)
	*freq = cal_dfs_cached_get_rate(adev->cal_id);
#endif /* CONFIG_CAL_IF */
#else
	*freq = adev->devfreq->previous_freq;
#endif /* CONFIG_DRM_SGPU_EXYNOS */

	return 0;
}

static void sgpu_devfreq_data_deinit(struct devfreq *df)
{
	struct devfreq_dev_status *stat = &df->last_status;
	struct sgpu_devfreq_data *data = stat->private_data;
	struct sgpu_cpu_boost_data *cdata = &data->cpu_boost_data;
	int i;

	for (i = 0; i < cdata->qos_req_num; i++)
		freq_qos_tracer_remove_request(&cdata->qos_req[i]);

	kfree(data->cpu_boost_data.qos_req);
	kfree(data);
	stat->private_data = NULL;
}

static void sgpu_devfreq_exit(struct device *dev)
{
	struct drm_device *ddev = dev_get_drvdata(dev);
	struct amdgpu_device *adev = drm_to_adev(ddev);

#ifdef CONFIG_DRM_SGPU_EXYNOS
	exynos_interface_deinit(adev->devfreq);
#endif /* CONFIG_DRM_SGPU_EXYNOS */
	sgpu_governor_deinit(adev->devfreq);
	sgpu_devfreq_data_deinit(adev->devfreq);

	kfree(adev->devfreq->profile);

	sgpu_afm_fini(adev);

	return;
}

int sgpu_devfreq_init(struct amdgpu_device *adev)
{
	struct devfreq_dev_profile *dp;
	int ret = 0;

	dp = kzalloc(sizeof(struct devfreq_dev_profile), GFP_KERNEL);
	if (!dp)
		return -ENOMEM;

	dp->target = sgpu_devfreq_target;
	dp->get_dev_status = sgpu_devfreq_status;
	dp->get_cur_freq = sgpu_devfreq_cur_freq;
	dp->exit = sgpu_devfreq_exit;
	dp->timer = DEVFREQ_TIMER_DELAYED;

	/* Initialize DIDT/EDC variables */
	vangogh_lite_didt_edc_init(adev);

	ret = sgpu_gvf_init(adev);
	if (ret)
		dev_err(adev->dev, "GPU Virtual Frequency init failed\n");

	ret = sgpu_governor_init(adev->dev, dp);
	if (ret)
		goto err_gov;

	adev->devfreq = devfreq_add_device(adev->dev, dp, "sgpu_governor", NULL);
	if (IS_ERR(adev->devfreq)) {
		dev_err(adev->dev, "Unable to register with devfreq %d\n", ret);
		ret = PTR_ERR(adev->devfreq);
		goto err_devfreq;
	}

	adev->devfreq->suspend_freq = dp->initial_freq;

	ret = sgpu_create_sysfs_file(adev->devfreq);
	if (ret) {
		dev_err(adev->dev, "Unable to create sysfs node %d\n", ret);
		goto err_sysfs;
	}

#ifdef CONFIG_DRM_SGPU_EXYNOS
	ret = exynos_interface_init(adev->devfreq);
	if (ret) {
		dev_err(adev->dev, "Unable to create exynos interface %d\n", ret);
		goto err_sysfs;
	}
#endif /* CONFIG_DRM_SGPU_EXYNOS */
	return ret;

err_sysfs:
	devfreq_remove_device(adev->devfreq);
err_devfreq:
	sgpu_governor_deinit(adev->devfreq);
	sgpu_gvf_fini(adev);
err_gov:
	kfree(dp);
	return ret;
}

static void get_cal_min_max_freq(unsigned int cal_id, unsigned long *minfreq,
				 unsigned long *maxfreq)
{
#if IS_ENABLED(CONFIG_CAL_IF)
	*maxfreq = cal_dfs_get_max_freq(cal_id);
	*minfreq = cal_dfs_get_min_freq(cal_id);
#else
	*maxfreq = *minfreq = 303000;
#endif /* CONFIG_CAL_IF */
}

static void sgpu_devfreq_dm_init(struct device *dev, struct sgpu_devfreq_data *data,
			      struct devfreq_dev_profile *dp, unsigned long max_freq,
			      unsigned long min_freq)
{
#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	if (of_property_read_u32(dev->of_node, "dm_type", &data->dm_type))
		/* DM_G3D = 0x0A */
		data->dm_type = 10;
	exynos_dm_data_init(data->dm_type, data,
			min_freq, max_freq, dp->initial_freq);

	register_exynos_dm_freq_scaler(data->dm_type,
			sgpu_dm_freq_scaler);
#endif /* CONFIG_EXYNOS_ESCA_DVFS_MANAGER */
}

static void sgpu_devfreq_request_init_freq(struct amdgpu_device *adev,
					   struct sgpu_devfreq_data *data,
			      		   struct devfreq_dev_profile *dp,
					   unsigned long boot_freq)
{
	sgpu_devfreq_request_freq(adev, data->dm_type, &dp->initial_freq);
#if IS_ENABLED(CONFIG_EXYNOS_ESCA_DVFS_MANAGER)
	data->old_freq = dp->initial_freq;
#endif
}

static struct sgpu_cpu_boost_data *sgpu_sdev_to_cdata(struct amdgpu_device *adev)
{
	struct devfreq *df = adev->devfreq;
	struct sgpu_devfreq_data *data = df->last_status.private_data;
	struct sgpu_cpu_boost_data *cdata = &data->cpu_boost_data;

	return cdata;
}

#define BIG_CPU_BOOST_FREQ 3552000
void sgpu_devfreq_set_big_cpu_boost(struct amdgpu_device *adev)
{
	struct sgpu_cpu_boost_data *cdata = sgpu_sdev_to_cdata(adev);
	int cpu_boost_idx = cdata->qos_req_num - 1;

	if (cpu_boost_idx < 0)
		return;

	struct cluster_cpu_boost *boost = &cdata->cluster_boost[cpu_boost_idx];

	freq_qos_update_request(&boost->big_freqreq, BIG_CPU_BOOST_FREQ);
}

void sgpu_devfreq_unset_big_cpu_boost(struct amdgpu_device *adev)
{
	struct sgpu_cpu_boost_data *cdata = sgpu_sdev_to_cdata(adev);
	int cpu_boost_idx = cdata->qos_req_num - 1;

	if (cpu_boost_idx < 0)
		return;

	struct cluster_cpu_boost *boost = &cdata->cluster_boost[cpu_boost_idx];

	freq_qos_update_request(&boost->big_freqreq, 0);
}

void sgpu_devfreq_close_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv)
{
	int i;

	flush_work(&fpriv->boostdata.boost_w);
	flush_delayed_work(&fpriv->boostdata.unboost_dw);

	for (i = 0; i < LF_CLUSTER_NUM; i++) {
		if (fpriv->boostdata.freqreq[i].qos)
			freq_qos_tracer_remove_request(&fpriv->boostdata.freqreq[i]);
	}
}

void sgpu_devfreq_cpu_boost_work(struct work_struct *work)
{
	struct shboost_data *sh = container_of(work, struct shboost_data, boost_w);
	struct sgpu_cpu_boost_data *cdata = sgpu_sdev_to_cdata(sh->adev);
	u32 cpu_ids[LF_CLUSTER_NUM] = {0, 3};
	struct cpufreq_policy *policy;
	int i;

	for (i = 0; i < LF_CLUSTER_NUM; i++) {
		if (sh->freqreq[i].qos)
			freq_qos_update_request(&sh->freqreq[i], cdata->cpu_max_freq[i]);
		else {
			policy = cpufreq_cpu_get(cpu_ids[i]);
			if (!policy)
				continue;
			freq_qos_tracer_add_request(&policy->constraints, &sh->freqreq[i],
							FREQ_QOS_MIN, cdata->cpu_max_freq[i]);
			cpufreq_cpu_put(policy);
		}
	}

	mod_delayed_work(system_wq, &sh->unboost_dw, msecs_to_jiffies(50));
}

void sgpu_devfreq_set_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv)
{
	struct sgpu_cpu_boost_data *cdata = sgpu_sdev_to_cdata(adev);
	int other_cpu = cpumask_any_but(cpu_online_mask, get_cpu());

	put_cpu();

	if (!cdata)
		return;

	schedule_work_on(other_cpu, &fpriv->boostdata.boost_w);
}

void sgpu_devfreq_unset_shader_cpu_boost(struct amdgpu_device *adev, struct amdgpu_fpriv *fpriv)
{
	struct sgpu_cpu_boost_data *cdata = sgpu_sdev_to_cdata(adev);

	if (!cdata)
		return;

	cancel_work_sync(&fpriv->boostdata.boost_w);
	flush_delayed_work(&fpriv->boostdata.unboost_dw);
}

void sgpu_devfreq_cpu_unboost_work(struct work_struct *work)
{
	struct shboost_data *sh = container_of(work, struct shboost_data, unboost_dw.work);
	int i;

	for (i = 0; i < LF_CLUSTER_NUM; i++) {
		if (sh->freqreq[i].qos)
			freq_qos_update_request(&sh->freqreq[i], 0);
	}
}

void sgpu_devfreq_set_cpu_boost(struct sgpu_cpu_boost_data *cdata, bool set_cpu_boost)
{
	struct freq_qos_request *qos_req = cdata->qos_req;
	int i;

	for (i = 0; i < cdata->qos_req_num; i++) {
		if (set_cpu_boost)
			freq_qos_update_request(&qos_req[i], cdata->cpu_max_freq[i]);
		else
			freq_qos_update_request(&qos_req[i], 0);
	}
}

static int sgpu_cpu_freq_boost_init(struct amdgpu_device *adev, struct sgpu_cpu_boost_data *cdata)
{
	struct cpufreq_policy *policy;
	struct device_node *cpus, *map, *cluster, *cpu_node;
	char cluster_name[20];
	u32 cpu_ids[NR_CPUS], set_cpus, cluster_count;
	int i = 0;
	struct freq_qos_request *qos_req;

	cpus = of_find_node_by_path("/cpus");
	if (!cpus)
		return 0;

	map = of_get_child_by_name(cpus, "cpu-map");
	if (!map)
		return 0;

	cluster_count = of_get_child_count(map);
	set_cpus = 0;

	for (i = 0; i < cluster_count; i++) {
		snprintf(cluster_name, sizeof(cluster_name), "cluster%d", i);
		cluster = of_get_child_by_name(map, cluster_name);
		cpu_node = of_get_child_by_name(cluster, "core0");
		if (cpu_node) {
			cpu_node = of_parse_phandle(cpu_node, "cpu", 0);
			cpu_ids[set_cpus] = of_cpu_node_to_id(cpu_node);
			set_cpus++;
		}
	}

	if (!set_cpus)
		return 0;

	qos_req = kcalloc(set_cpus, sizeof(struct freq_qos_request), GFP_KERNEL);
	if (!qos_req)
		return -ENOMEM;

	for (i = 0 ; i < set_cpus; i++) {
		policy = cpufreq_cpu_get(cpu_ids[i]);
		if (policy) {
			freq_qos_tracer_add_request(&policy->constraints, &qos_req[i],
						    FREQ_QOS_MIN, 0);
			freq_qos_tracer_add_request(&policy->constraints,
						    &cdata->cluster_boost[i].big_freqreq,
						    FREQ_QOS_MIN, 0);
			cdata->cpu_max_freq[i] = policy->cpuinfo.max_freq;
			cpufreq_cpu_put(policy);
		} else {
			while (i-- > 0) {
				freq_qos_tracer_remove_request(&qos_req[i]);
				freq_qos_tracer_remove_request(&cdata->cluster_boost[i].big_freqreq);
			}
			kfree(qos_req);
			memset(cdata, 0, sizeof(struct sgpu_cpu_boost_data));
			return 0;
		}
	}

	cdata->qos_req = qos_req;
	cdata->qos_req_num = set_cpus;

	dev_info(adev->dev, "cpu-freq boosting is supported!\n");

	return 0;
}

static void user_throttle_hint_min(struct work_struct *work)
{
	struct sgpu_devfreq_data *df_data = container_of(work, struct sgpu_devfreq_data,
							 user_throttle_hint_min_work);
	struct amdgpu_device *adev = df_data->adev;

	gpu_user_throttle_hint_update_maxlock(adev->devfreq->scaling_min_freq);
}

static void user_throttle_hint_max(struct work_struct *work)
{
	struct sgpu_devfreq_data *df_data = container_of(work, struct sgpu_devfreq_data,
							 user_throttle_hint_max_work);
	struct amdgpu_device *adev = df_data->adev;
	struct utilization_data *data = &df_data->udata;
	unsigned long flags;

	gpu_user_throttle_hint_update_maxlock(adev->devfreq->scaling_max_freq);

	spin_lock_irqsave(&data->lock, flags);

	df_data->user_throttle_hint = AMDGPU_IB_FLAGS_THROTTLE_HIGH;
	df_data->cl_boost_disable &= ~(CL_BOOST_DISABLE_HINT_MASK);

	df_data->user_throttle_hint_need_restore = false;

	spin_unlock_irqrestore(&data->lock, flags);
}

int sgpu_devfreq_data_init(struct amdgpu_device *adev, struct devfreq *df)
{
	int ret = 0, i;
	uint32_t dt_freq;
	unsigned long max_freq, min_freq;
	unsigned long cal_maxfreq, cal_minfreq, boot_freq;
	struct device *dev = adev->dev;
	struct devfreq_dev_profile *dp = df->profile;
	struct devfreq_dev_status *stat = &df->last_status;
	struct sgpu_devfreq_data *data = kzalloc(sizeof(struct sgpu_devfreq_data),
						GFP_KERNEL);

	if (!data)
		return -ENOMEM;

	data->adev = adev;
	data->devfreq = df;
	data->valid_time = sgpu_devfreq_polling_ms;
	data->cl_boost_disable = 0;
	data->cl_boost_status = false;
	data->user_throttle_hint = AMDGPU_IB_FLAGS_THROTTLE_HIGH;
	INIT_WORK(&data->user_throttle_hint_min_work, user_throttle_hint_min);
	INIT_WORK(&data->user_throttle_hint_max_work, user_throttle_hint_max);

	get_cal_min_max_freq(adev->cal_id, &cal_minfreq, &cal_maxfreq);

	boot_freq = dp->initial_freq;

	ret = of_property_read_u32(dev->of_node, "max_freq", &dt_freq);
	if (!ret) {
		max_freq = (unsigned long)dt_freq;
		max_freq = min(max_freq, cal_maxfreq);
	} else {
		max_freq = cal_maxfreq;
	}

	ret = of_property_read_u32(dev->of_node, "min_freq", &dt_freq);
	if (!ret) {
		min_freq = (unsigned long)dt_freq;
		min_freq = max(min_freq, cal_minfreq);
	} else {
		min_freq = cal_minfreq;
	}

	min_freq = min(max_freq, min_freq);

	for (i = 0; i < dp->max_state; i++) {
		uint32_t freq = dp->freq_table[i];

		if (freq == dp->initial_freq) {
			data->current_level = i;
			break;
		}
	}

	data->gvf_start_level = dp->max_state - sgpu_gvf_get_max_level(adev);

	sgpu_devfreq_dm_init(dev, data, dp, max_freq, min_freq);

	sgpu_devfreq_request_init_freq(adev, data, dp, boot_freq);

	sgpu_devfreq_swat_enable(adev);

	ret = sgpu_cpu_freq_boost_init(adev, &data->cpu_boost_data);
	if (ret)
		return ret;

	/* initialize utilization data */
	sgpu_utilization_init(&data->udata);

	stat->private_data = data;
	return 0;
}

static uint64_t time_in_state[TABLE_MAX];
void sgpu_devfreq_time_in_state_update(struct amdgpu_device *adev, uint64_t diff_time)
{
	struct devfreq *df = adev->devfreq;
	int lev, prev_lev = df->profile->max_state;

	for (lev = 0; lev < df->profile->max_state; lev++) {
		if (df->previous_freq == df->profile->freq_table[lev]) {
			prev_lev = lev;
			break;
		}
	}

	time_in_state[prev_lev] += diff_time;
}

ssize_t sgpu_devfreq_time_in_state_show(struct amdgpu_device *adev, char *buf)
{
	struct devfreq *df = adev->devfreq;
	struct sgpu_pm_monitor *monitor = &adev->pm_monitor;
	int i;
	ssize_t count = 0;

	if (atomic_read(&df->suspend_count) > 0 || df->stop_polling)
		goto print;

	sgpu_pm_monitor_update(adev, monitor->pm_stats.power_status);

print:
	count += scnprintf(&buf[count], PAGE_SIZE - count,
			   "    FREQ    TIME(us)\n");
	for (i = 0; i < df->profile->max_state; i++) {
		count += scnprintf(&buf[count], PAGE_SIZE - count,
				   "%8lu  %10llu\n", df->profile->freq_table[i],
				   time_in_state[i] / 1000);
	}

	count += scnprintf(&buf[count], PAGE_SIZE - count, "\n  IFPO  %12lluus\n",
			monitor->pm_stats.state_time[SGPU_POWER_STATE_IFPO] / 1000);

	count += scnprintf(&buf[count], PAGE_SIZE - count, "  PWRUP %12lluus\n",
			monitor->pm_stats.state_time[SGPU_POWER_STATE_PWRUP] / 1000);

	return count;
}

void sgpu_devfreq_time_in_state_freq_change(struct amdgpu_device *adev)
{
	struct sgpu_pm_monitor *monitor = &adev->pm_monitor;

	if (monitor->pm_stats.power_status == SGPU_POWER_STATE_PWRUP)
		sgpu_pm_monitor_update(adev, SGPU_POWER_STATE_PWRUP);
}
