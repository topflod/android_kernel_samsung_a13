// SPDX-License-Identifier: GPL-2.0
/*
 *Copyright (C) 2019-2021 Advanced Micro Devices, Inc.
 */
#include "amdgpu.h"
#include "nv.h"

#include "soc15_common.h"
#include "soc15_hw_ip.h"

#include "vangogh_lite_ip_offset.h"
#include "gc/gc_10_4_0_offset.h"
#include "gc/gc_10_4_0_sh_mask.h"
#include "vangogh_lite_reg.h"

#include "sgpu_bpmd.h"

#include <linux/delay.h>
#include <linux/devfreq.h>
#ifdef CONFIG_DRM_SGPU_EXYNOS
#include <soc/samsung/exynos-smc.h>
#include <soc/samsung/exynos/debug-snapshot.h>
#include <soc/samsung/exynos/exynos-soc.h>
#endif

/* TODO, remove some IP's definitions */
int vangogh_lite_reg_base_init(struct amdgpu_device *adev)
{
	u32 i;

	for (i = 0 ; i < MAX_INSTANCE ; ++i) {
		adev->reg_offset[GC_HWIP][i] = (u32 *)(&GC_BASE.instance[i]);
		adev->reg_offset[NBIO_HWIP][i] =
				(u32 *)(&NBIO_BASE.instance[i]);
	}

	return 0;
}

/* TODO: GFXSW-3317 This code will be removed at silicon */
void vangogh_lite_gpu_hard_reset(struct amdgpu_device *adev)
{
#ifdef CONFIG_DRM_SGPU_EXYNOS
	exynos_smc(0x82000520, 0x10002, 0, 0);
#else
	uint32_t value = 0;

	WREG32_SOC15(GC, 0, mmRSMU_HARD_RESETB_GC, 0x0);
	msleep(1);
	value = REG_SET_FIELD(value, RSMU_HARD_RESETB_GC, RSMU_HARD_RESETB, 1);
	WREG32_SOC15(GC, 0, mmRSMU_HARD_RESETB_GC, value);
#endif /* CONFIG_DRM_SGPU_EXYNOS */
}

void vangogh_lite_gpu_soft_reset(struct amdgpu_device *adev)
{
	uint32_t value = 0;

	value = REG_SET_FIELD(value, RLC_RLCS_GRBM_SOFT_RESET, RESET, 1);
	WREG32_SOC15(GC, 0, mmRLC_RLCS_GRBM_SOFT_RESET, value);
}

static void request_gpu_acem_quiesce(struct amdgpu_device *adev)
{
	u32 val = RREG32_SOC15(GC, 0, mmGL2ACEM_RST);

	amdgpu_gfx_select_se_sh(adev, 0xffffffff, 0xffffffff, 0xffffffff);

	val = REG_SET_FIELD(val, GL2ACEM_RST, SRT_ST, 1);
	WREG32_SOC15(GC, 0, mmGL2ACEM_RST, val);
}

static int poll_gpu_acem_quiesce(struct amdgpu_device *adev)
{
	u32 val, quiescent = GL2ACEM_RST__SRT_CP_MASK;
	int i;

	for (i = 0; i < adev->gl2acem_instances_count; i++) {
		WREG32_SOC15(GC, 0, mmGRBM_GFX_INDEX, i);

		val = RREG32_SOC15(GC, 0, mmGL2ACEM_RST);
		quiescent &= (val & GL2ACEM_RST__SRT_CP_MASK);
	}

	if (!quiescent)
		return -EBUSY;

	return 0;
}

void vangogh_lite_gpu_quiesce(struct amdgpu_device *adev)
{
	u32 polling_us = QUIESCE_TIMEOUT_US;
	int r;

	mutex_lock(&adev->grbm_idx_mutex);
	request_gpu_acem_quiesce(adev);

	while (polling_us) {
		r = poll_gpu_acem_quiesce(adev);
		if (!r) {
			mutex_unlock(&adev->grbm_idx_mutex);
			return;
		}

		udelay(QUIESCE_WAIT_US);
		polling_us -= QUIESCE_WAIT_US;
	}
	mutex_unlock(&adev->grbm_idx_mutex);

#ifdef CONFIG_DRM_SGPU_BPMD
	if (adev->bpmd.funcs != NULL)
		sgpu_bpmd_dump(adev);
#endif  /* CONFIG_DRM_SGPU_BPMD */

	dev_err(adev->dev, "HW defect detected : ACEM quiesce fail!\n");
	sgpu_debug_snapshot_expire_watchdog(adev, "GPU ACEM quiesce fail");
}

#if IS_ENABLED(CONFIG_DRM_SGPU_DVFS)
static int vangogh_lite_didt_edc_dt_array_init(struct amdgpu_device *adev, const char *prop,
					       struct sgpu_indirect_reg *ind_reg, u32 array_size)
{
	struct device *dev = adev->dev;
	int elems, ret = 0;
	u32 *array;
	int i;

	elems = of_property_count_u32_elems(dev->of_node, prop);
	if (elems <= 0)
		return 0;
	else if (elems % 2) {
		DRM_ERROR("Invalid element count: property(%s) elements(%d)\n", prop, elems);
		return -EINVAL;
	}

	array = kcalloc(elems, sizeof(uint32_t), GFP_KERNEL);
	if (!array)
		return -ENOMEM;

	ret = of_property_read_u32_array(dev->of_node, prop, array, elems);
	if (ret) {
		DRM_ERROR("failed to read %s property in dt\n", prop);
		goto out;
	}

	for (i = 0; i < elems; i += 2) {
		u32 index = array[i];
		u32 value = array[i + 1];

		if (index >= array_size) {
			DRM_ERROR("failed to add index %#x value %#010x to %s list\n",
				  index, value, prop);
			ret = -EINVAL;
			goto out;
		}

		ind_reg[index].value = value;
		ind_reg[index].set = true;
	}

out:
	kfree(array);

	return ret;
}

static void vangogh_lite_didt_edc_normal_reg_init(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;

	didt_edc->regs[GC_EDC_THRESHOLD_IDX].name = "GC_EDC_THRESHOLD";
	didt_edc->regs[GC_EDC_THRESHOLD_IDX].value = 0x3d0900;
	didt_edc->regs[EDC_HYSTERESIS_CNTL_IDX].name = "EDC_HYSTERESIS_CNTL";
	didt_edc->regs[EDC_HYSTERESIS_CNTL_IDX].value = 0x108001;
	didt_edc->regs[GC_EDC_CTRL_IDX].name = "GC_EDC_CTRL";
	didt_edc->regs[GC_EDC_CTRL_IDX].value = 0x7801;
	didt_edc->regs[SE_CAC_CTRL_2_IDX].name = "SE_CAC_CTRL_2";
	didt_edc->regs[SE_CAC_CTRL_2_IDX].value = 0x10;
	didt_edc->regs[GC_CAC_CTRL_2_IDX].name = "GC_CAC_CTRL_2";
	if (AMDGPU_IS_MGFX4(adev->grbm_chip_rev))
		didt_edc->regs[GC_CAC_CTRL_2_IDX].value = 0xc00d;
	else
		didt_edc->regs[GC_CAC_CTRL_2_IDX].value = 0x8;
}

void vangogh_lite_didt_edc_init(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	int ret;

	ret = vangogh_lite_didt_edc_dt_array_init(adev, "didt", didt_edc->didt,
						  SGPU_DIDT_ARRAY_SIZE);
	if (ret)
		goto err;
	ret = vangogh_lite_didt_edc_dt_array_init(adev, "se_cac", didt_edc->se_cac,
						  SGPU_SE_CAC_ARRAY_SIZE);
	if (ret)
		goto err;

	vangogh_lite_didt_edc_normal_reg_init(adev);

	didt_edc->didt_enable_default = didt_edc->didt[ixDIDT_SQ_CTRL0].value;
	didt_edc->edc_enable_default = didt_edc->didt[ixDIDT_SQ_EDC_CTRL].value;

	ret = of_property_read_u32(adev->pldev->dev.of_node, "didt_threshold",
				   &didt_edc->didt_threshold_freq);
	ret |= of_property_read_u32(adev->pldev->dev.of_node, "edc_threshold",
				   &didt_edc->edc_threshold_freq);
	if (ret) {
		DRM_ERROR("failed to read didt/edc threshold property in dt\n");
		goto err;
	}

	didt_edc->enable = true;
	didt_edc->didt_enable = false;
	didt_edc->edc_enable = false;

	return;
err:
	didt_edc->enable = false;
	return;
}

static void vangogh_lite_didt_enable(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	uint32_t value = 0;

	if (didt_edc->didt_enable)
		return;

	didt_edc->didt_enable = true;
	value = REG_SET_FIELD(didt_edc->didt_enable_default, DIDT_SQ_CTRL0, DIDT_CTRL_EN, 1);
	WREG32_DIDT(ixDIDT_SQ_CTRL0, value);

	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "didt enable 0x%08x\n",
			RREG32_DIDT(ixDIDT_SQ_CTRL0));
}

static void vangogh_lite_didt_disable(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	uint32_t value = 0;

	if (!didt_edc->didt_enable)
		return;

	didt_edc->didt_enable = false;
	value = REG_SET_FIELD(didt_edc->didt_enable_default, DIDT_SQ_CTRL0, DIDT_CTRL_EN, 0);
	WREG32_DIDT(ixDIDT_SQ_CTRL0, value);

	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "didt disable 0x%08x\n",
			RREG32_DIDT(ixDIDT_SQ_CTRL0));
}

static void vangogh_lite_edc_enable(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	uint32_t value = 0;

	if (didt_edc->edc_enable)
		return;

	didt_edc->edc_enable = true;

#if IS_ENABLED(CONFIG_GPU_VERSION_M4)
	value = REG_SET_FIELD(didt_edc->regs[SE_CAC_CTRL_2_IDX].value,
			      SE_CAC_CTRL_2, CAC_ENABLE, 1);
	value = REG_SET_FIELD(value, SE_CAC_CTRL_2, SE_LCAC_ENABLE, 1);
	WREG32_SOC15(GC, 0, mmSE_CAC_CTRL_2, value);
#endif
	value = REG_SET_FIELD(didt_edc->edc_enable_default, DIDT_SQ_EDC_CTRL, EDC_EN, 1);
	WREG32_DIDT(ixDIDT_SQ_EDC_CTRL, value);

	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "edc enable 0x%08x\n",
			RREG32_DIDT(ixDIDT_SQ_EDC_CTRL));
}

static void vangogh_lite_edc_disable(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	uint32_t value = 0;

	if (!didt_edc->edc_enable)
		return;

	didt_edc->edc_enable = false;

#if IS_ENABLED(CONFIG_GPU_VERSION_M4)
	WREG32_SOC15(GC, 0, mmSE_CAC_CTRL_2, didt_edc->regs[SE_CAC_CTRL_2_IDX].value);
#endif
	value = REG_SET_FIELD(didt_edc->edc_enable_default, DIDT_SQ_EDC_CTRL, EDC_EN, 0);
	WREG32_DIDT(ixDIDT_SQ_EDC_CTRL, value);

	SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "edc disable 0x%08x\n",
			RREG32_DIDT(ixDIDT_SQ_EDC_CTRL));
}

static void vangogh_lite_didt_register_resume(struct amdgpu_device *adev)
{
	struct sgpu_indirect_reg *didt = adev->didt_edc.didt;
	int i;

	for (i = 0; i < SGPU_DIDT_ARRAY_SIZE; i++) {
		if (!didt[i].set)
			continue;
		WREG32_DIDT(i, didt[i].value);
	}
}

#if IS_ENABLED(CONFIG_GPU_VERSION_M4)
static void vangogh_lite_se_cac_register_resume(struct amdgpu_device *adev)
{
	struct sgpu_indirect_reg *se_cac = adev->didt_edc.se_cac;
	int i;

	for (i = 0; i < SGPU_SE_CAC_ARRAY_SIZE; i++) {
		if (!se_cac[i].set)
			continue;
		WREG32_SE_CAC(i, se_cac[i].value);
	}
}
#endif

void vangogh_lite_didt_edc_resume(struct amdgpu_device *adev)
{
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;

	if (!didt_edc->enable)
		return;

	didt_edc->didt_enable = false;
	didt_edc->edc_enable = false;

	WREG32_SOC15(GC, 0, mmGC_CAC_CTRL_2, didt_edc->regs[GC_CAC_CTRL_2_IDX].value);
#if IS_ENABLED(CONFIG_GPU_VERSION_M4)
	WREG32_SOC15(GC, 0, mmSE_CAC_CTRL_2, didt_edc->regs[SE_CAC_CTRL_2_IDX].value);
#endif
	WREG32_SOC15(GC, 0, mmDIDT_INDEX_AUTO_INCR_EN, 0x00000001);

	vangogh_lite_didt_register_resume(adev);
	vangogh_lite_didt_enable(adev);

#if IS_ENABLED(CONFIG_GPU_VERSION_M4)
	vangogh_lite_se_cac_register_resume(adev);
	WREG32_SOC15(GC, 0, mmGC_EDC_THRESHOLD, didt_edc->regs[GC_EDC_THRESHOLD_IDX].value);
	WREG32_SOC15(GC, 0, mmEDC_HYSTERESIS_CNTL, didt_edc->regs[EDC_HYSTERESIS_CNTL_IDX].value);
	WREG32_SOC15(GC, 0, mmGC_EDC_CTRL, didt_edc->regs[GC_EDC_CTRL_IDX].value);
#endif
}

void vangogh_lite_set_didt_edc(struct amdgpu_device *adev, unsigned long freq)
{
	struct devfreq *df = adev->devfreq;
	struct sgpu_didt_edc *didt_edc = &adev->didt_edc;
	bool didt_enable = didt_edc->didt_enable;
	bool edc_enable = didt_edc->edc_enable;

	if (!didt_edc->enable)
		return;

	/* in resume or ifpo power on case */
	if (freq == 0) {
		if (df->profile->get_cur_freq)
			df->profile->get_cur_freq(df->dev.parent, &freq);
		else
			freq = df->previous_freq;
	}

	/* DIDT */
	if (!didt_enable && freq >= didt_edc->didt_threshold_freq)
		vangogh_lite_didt_enable(adev);
	else if (didt_enable && freq < didt_edc->didt_threshold_freq)
		vangogh_lite_didt_disable(adev);

	/* EDC */
	if (!edc_enable && freq >= didt_edc->edc_threshold_freq)
		vangogh_lite_edc_enable(adev);
	else if (edc_enable && freq < didt_edc->edc_threshold_freq)
		vangogh_lite_edc_disable(adev);

	if (didt_enable != didt_edc->didt_enable || edc_enable != didt_edc->edc_enable)
		SGPU_LOG(adev, DMSG_INFO, DMSG_DVFS, "freq %lu didt_enable %d edc_enable %d",
			 freq, didt_edc->didt_enable ? 1:0, didt_edc->edc_enable ? 1:0);
}
#endif /* CONFIG_DRM_SGPU_DVFS */
