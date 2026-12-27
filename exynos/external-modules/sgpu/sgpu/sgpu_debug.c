// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2023 Samsung Electronics Co., Ltd.
 *              http://www.samsung.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 and
 * only version 2 as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#include <linux/pm_runtime.h>

#include "amdgpu.h"
#include "sgpu_debug.h"
#include "soc15_common.h"
#include "gc/gc_10_4_0_default.h"
#include "gc/gc_10_4_0_offset.h"
#include "nv.h"

#include <soc/samsung/exynos/debug-snapshot.h>

#if IS_ENABLED(CONFIG_EXYNOS_S2MPU)
#ifdef CONFIG_DRM_AMDGPU_DUMP
static void sgpu_show_asic_status(struct amdgpu_device *adev)
{
	if (adev->asic_funcs->get_asic_status)
		adev->asic_funcs->get_asic_status(adev, NULL, 0);
}
#else
#define sgpu_show_asic_status(adev) do { } while (0)
#endif

static const char * const s2mpu_fault_type[] = {"table walk", "permission", "unknown", "context"};
static const char *s2mpu_subsys[NR_SGPU_S2MPU_SUBSYS] = {"TZMP2_GPU", "G3D_TMR"};

static struct sgpu_debug *to_sgpu_debug(struct s2mpu_notifier_block *nb, const char *subsys)
{
	int i;

	for (i = 0; i < NR_SGPU_S2MPU_SUBSYS; i++)
		if (!strcmp(subsys, s2mpu_subsys[i]))
			return container_of(nb, struct sgpu_debug, s2mpu_nb[i]);

	return NULL;
}

static int sgpu_s2mpu_notifier_call(struct s2mpu_notifier_block *nb,
				    struct s2mpu_notifier_info *info)
{
	const char *faulttype = "unknown";
	struct sgpu_debug *debug;
	struct amdgpu_device *adev;

	debug = to_sgpu_debug(nb, info->subsystem);
	if (!debug)
		return S2MPU_NOTIFY_BAD;

	adev = container_of(debug, struct amdgpu_device, sgpu_debug);

	if ((info->fault_type > 0) && (info->fault_type <= FAULT_TYPE_CONTEXT_FAULT))
		faulttype = s2mpu_fault_type[info->fault_type - 1];

	pr_crit("S2MPU FAULT on %s %#lx (size %#x bytes, type %d(%s))\n",
		info->fault_rw ? "WRITE to" : "READ from", info->fault_addr,
		info->fault_len, info->fault_type, faulttype);

#if !defined(CONFIG_GPU_VERSION_M0) && !defined(CONFIG_GPU_VERSION_M1)
	pr_crit("GPU access address : 0x%x\n", RREG32_SOC15(GC, 0, mmGL2ACEM_STUS_ADDR));
#endif

	sgpu_show_asic_status(container_of(debug, struct amdgpu_device, sgpu_debug));

	return S2MPU_NOTIFY_BAD;
}

static void sgpu_register_s2mpu_notifier(struct amdgpu_device *adev)
{
	int i;

	for (i = 0; i < NR_SGPU_S2MPU_SUBSYS; i++) {
		adev->sgpu_debug.s2mpu_nb[i].subsystem = s2mpu_subsys[i];
		adev->sgpu_debug.s2mpu_nb[i].notifier_call = sgpu_s2mpu_notifier_call;
		if (!exynos_s2mpu_notifier_call_register(&adev->sgpu_debug.s2mpu_nb[i]))
			dev_info(adev->dev, "Registered S2MPU %s Notifier", s2mpu_subsys[i]);
	}
}
#else
#define sgpu_register_s2mpu_notifier(adev) do { } while (0)
#endif

static void sgpu_debug_clock_freeze(struct amdgpu_device *adev)
{
	if (!adev->cmu_mmio)
		return;

	/* clcok freeze - CMU_G3DCORE, ACEL part */
	writel(4, adev->cmu_mmio + 0x3000);
	writel(4, adev->cmu_mmio + 0x3004);
	writel(4, adev->cmu_mmio + 0x3008);
	writel(4, adev->cmu_mmio + 0x300c);
}

void sgpu_debug_snapshot_expire_watchdog(struct amdgpu_device *adev, const char *msg)
{
	sgpu_debug_clock_freeze(adev);

	dbg_snapshot_expire_watchdog_with_msg(msg);
}

bool sgpu_jobtimeout_to_panic_check(struct amdgpu_device *adev, int ring_type)
{
	if ((adev->sgpu_debug.gfx_jobtimeout_to_panic && ring_type == AMDGPU_RING_TYPE_GFX) ||
	    (adev->sgpu_debug.comp_jobtimeout_to_panic && ring_type == AMDGPU_RING_TYPE_COMPUTE))
		return true;

	return false;
}

/* This sfr is to find the address that gpu approaches in s2mpu situation.
 * The GPU's access to the address area below is not recorded. */
void sgpu_debug_set_gl2acem_address(struct amdgpu_device *adev)
{
	if (adev->runpm)
		pm_runtime_get_sync(adev->ddev.dev);

#if !defined(CONFIG_GPU_VERSION_M0) && !defined(CONFIG_GPU_VERSION_M1)
	WREG32_SOC15(GC, 0, mmGL2ACEM_ADDR_UP, 0xffffff);
	WREG32_SOC15(GC, 0, mmGL2ACEM_ADDR_LOW, 0x220000);
#endif

	if (adev->runpm)
		pm_runtime_put_sync(adev->ddev.dev);
}

void sgpu_debug_init(struct amdgpu_device *adev)
{
	sgpu_register_s2mpu_notifier(adev);
	sgpu_debug_set_gl2acem_address(adev);

	adev->sgpu_debug.gfx_jobtimeout_to_panic = sgpu_crash_on_exception & 1;
	adev->sgpu_debug.comp_jobtimeout_to_panic = (sgpu_crash_on_exception >> 1) & 1;
	adev->sgpu_debug.pagefault_to_panic = (sgpu_crash_on_exception >> 2) & 1;
	adev->sgpu_debug.hang_detection_to_panic = (sgpu_crash_on_exception >> 3) & 1;
}

void sgpu_add_job_history(struct amdgpu_ring *ring, struct amdgpu_job *job, struct dma_fence *fence)
{
	struct sgpu_job_history *history;
	int index;
	ktime_t diff;
	struct sgpu_job_history_entry *entry;

	history = &ring->job_history;
	index = atomic_inc_return(&history->count);
	index = (index - 1) % SGPU_JOB_HISTORY_MAX;
	entry = &history->entry[index];

	entry->pid = job->vm_pid;
	entry->tgid = job->vm_tgid;
	entry->ctx_seq = job->base.s_fence->finished.context;
	entry->handle = job->base.s_fence->finished.seqno;
	entry->error = job->base.s_fence->finished.error;
	entry->sync_seq = fence->seqno;
	entry->last_seq = atomic_read(&ring->fence_drv.last_seq);
	if (!dma_fence_is_signaled(fence)) {
		entry->is_start = 1;
		entry->timestamp = ktime_get_ns();
		entry->execution_time = ktime_set(0, 0);
	} else {
		entry->is_start = 0;
		entry->timestamp = fence->timestamp;
		diff = job->base.s_fence->scheduled.timestamp;
		entry->execution_time = ktime_sub(entry->timestamp, diff);
	}
}

void sgpu_job_dump(struct amdgpu_device *adev)
{
	struct amdgpu_ring *ring;
	int i, j, idx, end = 0, count = 0;
	struct sgpu_job_history *history;
	struct sgpu_job_history_entry *entry;
	static const char * const begin[] = {"end", "begin"};

	for (i = 0; i < adev->num_rings; ++i) {
		ring = adev->rings[i];
		history = &ring->job_history;
		end = atomic_read(&history->count);
		count = (end < SGPU_JOB_HISTORY_MAX) ? end : SGPU_JOB_HISTORY_MAX;
		dev_info(adev->dev, "[ring %d.%d] Total %d Jobs submitted\n",
			ring->funcs->type, ring->idx, atomic_read(&history->count));
		for (j = 0; j < count; j++) {
			idx = (end - count + j + SGPU_JOB_HISTORY_MAX) % SGPU_JOB_HISTORY_MAX;
			entry = &history->entry[idx];
			dev_info(adev->dev, "(%5lld.%09lld) %5s jobseq %d/%llu from tgid:pid %d:%d"
				" handle %llu@%llu error %d execution time %lld ns\n",
				entry->timestamp / NSEC_PER_SEC, entry->timestamp % NSEC_PER_SEC,
				begin[entry->is_start], entry->last_seq, entry->sync_seq,
				entry->pid, entry->tgid, entry->handle, entry->ctx_seq,
				entry->error, entry->execution_time);
		}
	}
}

void sgpu_debug_print_gpu_status(struct amdgpu_device *adev)
{
	struct device *dev = adev->dev;
	u32 i, gl2acem_stus[4];

	dev_info(dev, "GPU last header dump:\n");

	/* PFP, ME, MEC header dump needs only PIPEID==0 */
	mutex_lock(&adev->srbm_mutex);
	nv_grbm_select(adev, 0, 0, 0, 0);

	dev_info(dev, "PFP: ptr(%4x) %08x %08x %08x %08x %08x %08x %08x %08x\n",
		 RREG32_SOC15(GC, 0, mmCP_PFP_INSTR_PNTR),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_PFP_HEADER_DUMP));

	dev_info(dev, "ME : ptr(%4x) %08x %08x %08x %08x %08x %08x %08x %08x\n",
		 RREG32_SOC15(GC, 0, mmCP_ME_INSTR_PNTR),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_ME_HEADER_DUMP));

	dev_info(dev, "MEC: ptr(%4x) %08x %08x %08x %08x %08x %08x %08x %08x\n",
		 RREG32_SOC15(GC, 0, mmCP_MEC1_INSTR_PNTR),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP),
		 RREG32_SOC15(GC, 0, mmCP_MEC_ME1_HEADER_DUMP));

	mutex_unlock(&adev->srbm_mutex);

	dev_info(dev, "GPU HW status dump:\n");

	if (adev->gfx.config.max_shader_engines > 1) {
		dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x %20s %08x\n",
			 "GRBM_STATUS", RREG32_SOC15(GC, 0, mmGRBM_STATUS),
			 "GRBM_STATUS2", RREG32_SOC15(GC, 0, mmGRBM_STATUS2),
			 "GRBM_STATUS3", RREG32_SOC15(GC, 0, mmGRBM_STATUS3),
			 "GRBM_STATUS_SE0", RREG32_SOC15(GC, 0, mmGRBM_STATUS_SE0),
			 "GRBM_STATUS_SE1", RREG32_SOC15(GC, 0, mmGRBM_STATUS_SE1));
	} else {
		dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
			 "GRBM_STATUS", RREG32_SOC15(GC, 0, mmGRBM_STATUS),
			 "GRBM_STATUS2", RREG32_SOC15(GC, 0, mmGRBM_STATUS2),
			 "GRBM_STATUS3", RREG32_SOC15(GC, 0, mmGRBM_STATUS3),
			 "GRBM_STATUS_SE0", RREG32_SOC15(GC, 0, mmGRBM_STATUS_SE0));
	}

	dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
		 "CP_ME_CNTL", RREG32_SOC15(GC, 0, mmCP_ME_CNTL),
		 "CP_MEC_CNTL", RREG32_SOC15(GC, 0, mmCP_MEC_CNTL),
		 "CP_VMID", RREG32_SOC15(GC, 0, mmCP_VMID),
		 "CP_VMID_STATUS", RREG32_SOC15(GC, 0, mmCP_VMID_STATUS));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
		 "CP_STAT", RREG32_SOC15(GC, 0, mmCP_STAT),
		 "CP_BUSY_STAT", RREG32_SOC15(GC, 0, mmCP_BUSY_STAT),
		 "CP_CNTX_STAT", RREG32_SOC15(GC, 0, mmCP_CNTX_STAT),
		 "CP_CSF_STAT", RREG32_SOC15(GC, 0, mmCP_CSF_STAT));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x\n",
		 "CP_CPC_STATUS", RREG32_SOC15(GC, 0, mmCP_CPC_STATUS),
		 "CP_CPC_BUSY_STAT", RREG32_SOC15(GC, 0, mmCP_CPC_BUSY_STAT),
		 "CP_CPC_STALLED_STAT1", RREG32_SOC15(GC, 0, mmCP_CPC_STALLED_STAT1));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x\n",
		 "CP_CPF_STATUS", RREG32_SOC15(GC, 0, mmCP_CPF_STATUS),
		 "CP_CPF_BUSY_STAT", RREG32_SOC15(GC, 0, mmCP_CPF_BUSY_STAT),
		 "CP_CPF_STALLED_STAT1", RREG32_SOC15(GC, 0, mmCP_CPF_STALLED_STAT1));

	mutex_lock(&adev->grbm_idx_mutex);
	for (i = 0; i < adev->gl2acem_instances_count; ++i) {
		/* Select instance to check */
		WREG32_SOC15(GC, 0, mmGRBM_GFX_INDEX, i);
		gl2acem_stus[i] = RREG32_SOC15(GC, 0, mmGL2ACEM_STUS);
	}
	/* Unlock and restore index */
	mutex_unlock(&adev->grbm_idx_mutex);

	dev_info(dev, "%20s %08x %20s %08x %20s %8x %20s %08x/%08x/%08x/%08x\n",
		 "GL2C_STATUS", RREG32_SOC15(GC, 0, mmGL2C_STATUS),
		 "GL2C_STATUS1", RREG32_SOC15(GC, 0, mmGL2C_STATUS1),
		 "ACEM instance count", adev->gl2acem_instances_count,
		 "GL2ACEM_STUS", gl2acem_stus[0], gl2acem_stus[1],
		 gl2acem_stus[2], gl2acem_stus[3]);

	dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
		 "GL2C_CTRL", RREG32_SOC15(GC, 0, mmGL2C_CTRL),
		 "GL2C_CTRL2", RREG32_SOC15(GC, 0, mmGL2C_CTRL2),
		 "GL2C_CTRL3", RREG32_SOC15(GC, 0, mmGL2C_CTRL3),
		 "GL2C_CTRL4", RREG32_SOC15(GC, 0, mmGL2C_CTRL4));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
		 "GL1C_UTCL0_STATUS", RREG32_SOC15(GC, 0, mmGL1C_UTCL0_STATUS),
		 "UTCL1_STATUS", RREG32_SOC15(GC, 0, mmUTCL1_STATUS),
		 "GCR_CMD_STATUS", RREG32_SOC15(GC, 0, mmGCR_CMD_STATUS),
		 "CPF_UTCL1_STATUS", RREG32_SOC15(GC, 0, mmCPF_UTCL1_STATUS));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x %20s %08x\n",
		 "CPC_UTCL1_STATUS", RREG32_SOC15(GC, 0, mmCPC_UTCL1_STATUS),
		 "CPC_UTCL1_ERROR", RREG32_SOC15(GC, 0, mmCPC_UTCL1_ERROR),
		 "CPG_UTCL1_STATUS", RREG32_SOC15(GC, 0, mmCPG_UTCL1_STATUS),
		 "CPG_UTCL1_ERROR", RREG32_SOC15(GC, 0, mmCPG_UTCL1_ERROR));

	dev_info(dev, "%20s %08x %20s %08x %20s %08x\n",
		 "RLC_STAT", RREG32_SOC15(GC, 0, mmRLC_STAT),
		 "RLC_GPM_STAT", RREG32_SOC15(GC, 0, mmRLC_GPM_STAT),
		 "RLC_INT_STAT", RREG32_SOC15(GC, 0, mmRLC_INT_STAT));

	dev_info(dev, "%20s %08x %20s %08x\n",
		 "RLC_RLCS_GPM_STAT", RREG32_SOC15(GC, 0, mmRLC_RLCS_GPM_STAT),
		 "RLC_RLCS_CGCG_STATUS", RREG32_SOC15(GC, 0, mmRLC_RLCS_CGCG_STATUS));

	dev_info(adev->dev, "GPU unified firmware version %u.%u.%u RTL_CL %u\n",
		 adev->gfx.sgpu_fw_major_version,
		 adev->gfx.sgpu_fw_minor_version,
		 adev->gfx.sgpu_fw_option_version,
		 adev->gfx.sgpu_rtl_cl_number);
}
