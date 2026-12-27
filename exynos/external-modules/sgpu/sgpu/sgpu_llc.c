// SPDX-License-Identifier: GPL-2.0-only
/*
 * @file sgpu_llc.c
 * @copyright 2025 Samsung Electronics
 */

#include <soc/samsung/exynos-sci.h>
#include <soc/samsung/exynos-mpam.h>

#include "amdgpu.h"

bool sgpu_llc_is_enable_freq(struct amdgpu_device *adev, unsigned long freq)
{
	if (!adev->llc.llc_enable)
		return false;

	return adev->llc.llc_enable_freq <= freq;
}

int sgpu_llc_init(struct amdgpu_device *adev)
{
	struct sgpu_llc_config *llc_info = &adev->llc;
	int i = 0, elems = 0, ret = 0, index = 0;
	uint32_t *parsed_values, num_partition = 0;

	llc_info->llc_enable = false;
	llc_info->llc_partition_enable = false;

	ret = of_property_read_u32(adev->pldev->dev.of_node,
					"llc_enable_freq", &llc_info->llc_enable_freq);
	if (ret)
		return 0;

	llc_info->llc_enable = true;
	llc_info->llc_is_alloc = false;
	llc_info->total_ways = get_llc_way_max();

	/* get information for using llc partition */
	elems = of_property_count_u32_elems(adev->pldev->dev.of_node, "llc_info");
	if (elems <= 0)
		return 0;

	parsed_values = kcalloc(elems, sizeof(uint32_t), GFP_KERNEL);
	if (!parsed_values) {
		DRM_ERROR("failed to kcalloc in sgpu llc_init\n");
		return -ENOMEM;
	}

	ret = of_property_read_u32(adev->pldev->dev.of_node,
					"llc_way_size", &llc_info->way_size);
	ret |= of_property_read_u32_array(adev->pldev->dev.of_node,
					"llc_info", parsed_values, elems);

	if (ret) {
		DRM_ERROR("there's not enough info. for llc partition setting in DT (%d)\n", ret);
		goto failed;
	}

	num_partition = elems / 3;
	if (num_partition > SGPU_SOC_INFO_LLC_MAX_PARTITION) {
		DRM_ERROR("exceeded LLC partition max value (%d/%d)\n",
			  num_partition, SGPU_SOC_INFO_LLC_MAX_PARTITION);
		ret = -EINVAL;
		goto failed;
	}

	llc_info->num_partition = num_partition;
	llc_info->group_id = get_llc_shared_index("GPU");

	for (i = 0; i < elems; i += 3) {
		index = i / 3;

		llc_info->partition_config[index].region_index
				= LLC_REGION_GPU_MPAM0 + index;
		llc_info->partition_config[index].id = parsed_values[i];
		llc_info->partition_config[index].target_way = parsed_values[i + 1];
		llc_info->partition_config[index].num_way = parsed_values[i + 2];
	}

	llc_info->llc_partition_enable = true;

failed:
	kfree(parsed_values);

	return ret;
}

void sgpu_llc_get_partition_info(struct amdgpu_device *adev,
				struct sgpu_llc_partition_info *llc_info)
{
	int i = 0;
	uint32_t way_mask_start, way_mask_end;

	if (!adev->llc.llc_partition_enable) {
		memset(llc_info, 0, sizeof(*llc_info));
		return;
	}

	llc_info->way_size = adev->llc.way_size;
	llc_info->num_ways = adev->llc.total_ways;
	llc_info->nr_partition = adev->llc.num_partition;

	for (i = 0; i < llc_info->nr_partition; i++) {
		llc_info->partition[i].id = adev->llc.partition_config[i].id;

		if (adev->llc.partition_config[i].num_way > 0) {
			way_mask_start = adev->llc.partition_config[i].target_way;
			way_mask_end = adev->llc.partition_config[i].target_way +
				       adev->llc.partition_config[i].num_way - 1;
			llc_info->partition[i].way_mask = GENMASK(way_mask_end, way_mask_start);
		} else
			llc_info->partition[i].way_mask = 0;
	}
}

int sgpu_llc_alloc(struct amdgpu_device *adev)
{
	struct llc_shared_info shared_info;
	struct sgpu_llc_config *llc_info = &adev->llc;
	int i = 0, r = 0;

	if (!llc_info->llc_enable || llc_info->llc_is_alloc)
		return r;

	if (llc_info->llc_partition_enable) {
		shared_info.num_policy = llc_info->num_partition;
		shared_info.total_way = llc_info->total_ways;

		for (i = 0; i < shared_info.num_policy; i++) {
			shared_info.policy_info[i].region_index
				= llc_info->partition_config[i].region_index;
			shared_info.policy_info[i].target_way
				= llc_info->partition_config[i].target_way;
			shared_info.policy_info[i].num_way = llc_info->partition_config[i].num_way;

			r = llc_mpam_alloc(llc_info->partition_config[i].region_index, 0,
						llc_info->partition_config[i].id, 0, 1, 1);
			if (r) {
				DRM_ERROR("failed llc_mpam_alloc(%d), disable sgpu llc\n", r);
				llc_info->llc_partition_enable = false;
				return r;
			}
		}
		llc_shared_alloc(llc_info->group_id, &shared_info, 1);
	} else
		llc_region_alloc(LLC_REGION_GPU, 1, llc_info->total_ways);

	llc_info->llc_is_alloc = true;

	return r;
}

void sgpu_llc_free(struct amdgpu_device *adev)
{
	struct llc_shared_info shared_info = {0};
	struct sgpu_llc_config *llc_info = &adev->llc;

	if (!llc_info->llc_enable || !llc_info->llc_is_alloc)
		return;

	if (llc_info->llc_partition_enable)
		llc_shared_alloc(llc_info->group_id, &shared_info, 0);
	else
		llc_region_alloc(LLC_REGION_GPU, 0, 0);

	llc_info->llc_is_alloc = false;
}
