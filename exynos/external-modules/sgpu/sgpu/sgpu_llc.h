// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_llc.h
 * @copyright 2025 Samsung Electronics
 */

#ifndef __SGPU_LLC_H__
#define __SGPU_LLC_H__

struct sgpu_llc_config {
	bool llc_enable;
	bool llc_partition_enable;
	bool llc_is_alloc;

	uint32_t llc_enable_freq;

	unsigned int way_size;
	unsigned int total_ways;
	unsigned int num_partition;
	unsigned int group_id;

	struct sgpu_llc_partition_config {
		unsigned int region_index;
		unsigned int id;
		unsigned int target_way;
		unsigned int num_way;
	} partition_config[SGPU_SOC_INFO_LLC_MAX_PARTITION];
};

#if IS_ENABLED(CONFIG_EXYNOS_SCI)
int sgpu_llc_init(struct amdgpu_device *adev);
int sgpu_llc_alloc(struct amdgpu_device *adev);
void sgpu_llc_free(struct amdgpu_device *adev);
bool sgpu_llc_is_enable_freq(struct amdgpu_device *adev, unsigned long freq);
void sgpu_llc_get_partition_info(struct amdgpu_device *adev,
				 struct sgpu_llc_partition_info *llc_info);
#else
#define sgpu_llc_init(adev)                             (0)
#define sgpu_llc_alloc(adev)                            (0)
#define sgpu_llc_free(adev)                             do {} while (0)
#define sgpu_llc_is_enable_freq(adev, freq)             (0)
#define sgpu_llc_get_partition_info(adev, llc_info)     do {} while (0)
#endif /* CONFIG_EXYNOS_SCI */

#endif /* __SGPU_LLC_H__ */
