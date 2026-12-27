/* SPDX-License-Identifier: GPL-2.0 */
/*
***************************************************************************
*
*  Copyright (C) 2020 Advanced Micro Devices, Inc.  All rights reserved.
*
***************************************************************************/

#ifndef __AMDGPU_VANGOGH_REG_H__
#define __AMDGPU_VANGOGH_REG_H__

#define BG3D_PWRCTL_CTL1_OFFSET				0x0
#define BG3D_PWRCTL_CTL2_OFFSET				0x4
#define BG3D_PWRCTL_STATUS_OFFSET			0x8
#define BG3D_PWRCTL_LOCK_OFFSET				0xc
#define BG3D_PWRCTL_REFCNT				0x20
#define BG3D_PWRCTL_BUSYCNT				0x24
#define BG3D_PWRCTL_IFPOCNT				0x28
#define BG3D_PWRCTL_INTR_CTL_OFFSET			0x2c

#define BG3D_PWRCTL_CTL2_PMU_INTF_EN__SHIFT		0x0
#define BG3D_PWRCTL_CTL2_PMU_INTF_EN__MASK		0x00000001L
#define BG3D_PWRCTL_CTL2_GPUPWRREQ__SHIFT		0x1
#define BG3D_PWRCTL_CTL2_GPUPWRREQ__MASK		0x00000002L
#define BG3D_PWRCTL_CTL2_FAXI_MODE__SHIFT		0x3
#define BG3D_PWRCTL_CTL2_FAXI_MODE__MASK		0x00000008L
#define BG3D_PWRCTL_CTL2_GPURETEN_B__SHIFT		0x4
#define BG3D_PWRCTL_CTL2_GPURETEN_B__MASK		0x00000010L
#define BG3D_PWRCTL_CTL2_COLDVSGFXOFF__SHIFT		0x7
#define BG3D_PWRCTL_CTL2_COLDVSGFXOFF__MASK		0x00000180L
#define BG3D_PWRCTL_CTL2_GPUSEMODE__SHIFT		0x9
#define BG3D_PWRCTL_CTL2_GPUSEMODE__MASK		0x00000200L

#define BG3D_PWRCTL_STATUS_GPUSEMODE_VALUE__SHIFT	0x14
#define BG3D_PWRCTL_STATUS_LOCK_VALUE__SHIFT		0x18
#define BG3D_PWRCTL_STATUS_CPL_RESETN_MASK		0x00000001L
#define BG3D_PWRCTL_STATUS_GPUPWRACK_MASK		0x00000002L
#define BG3D_PWRCTL_STATUS_GPUPWRDNST_MASK		0x00010000L
#define BG3D_PWRCTL_STATUS_GPUSEMODE_VALUE_MASK		0x00100000L
#define BG3D_PWRCTL_STATUS_LOCK_VALUE_MASK		0x3F000000L
#define BG3D_PWRCTL_STATUS_GPUPWRREQ_VALUE_MASK		0x40000000L
#define BG3D_PWRCTL_STATUS_GPU_READY_MASK		0x80000000L

#define BG3D_PWRCTL_LOCK_GPU_READY_MASK			0x80000000L
#define BG3D_PWRCTL_LOCK_GPUPWRREQ_VALUE_MASK		0x40000000L
#define BG3D_PWRCTL_LOCK_LOCK_VALUE_MASK		0x3F000000L
#define BG3D_PWRCTL_LOCK_LOCK_VALUE__SHIFT		0x18

#define BG3D_PWRCTL_INTR_CTL_SAJC_ERR__SHIFT		0x0
#define BG3D_PWRCTL_INTR_CTL_SAJC_ERR_MASK		0x0000000FL

#define QUIESCE_WAIT_US					50
#define QUIESCE_TIMEOUT_US				10000

#define GC_EDC_THRESHOLD_IDX				0x0
#define EDC_HYSTERESIS_CNTL_IDX				0x1
#define GC_EDC_CTRL_IDX					0x2
#define GC_CAC_CTRL_2_IDX				0x3
#define SE_CAC_CTRL_2_IDX				0x4
#define DIRECT_REGS_MAX_NUM				0x5

#define SGPU_DIDT_ARRAY_SIZE				0x1D	/* 0x0 - 0x1C used */
#define SGPU_SE_CAC_ARRAY_SIZE				0x3E	/* 0x4 - 0x3D used */

struct sgpu_indirect_reg {
	u32 value;
	bool set;
};

struct sgpu_direct_reg {
	const char *name;
	uint32_t value;
};

struct sgpu_didt_edc {
	bool				enable;

	bool				didt_enable;
	unsigned int			didt_threshold_freq;
	uint32_t			didt_enable_default;

	bool				edc_enable;
	unsigned int			edc_threshold_freq;
	uint32_t			edc_enable_default;

	struct sgpu_indirect_reg	didt[SGPU_DIDT_ARRAY_SIZE];
	struct sgpu_indirect_reg	se_cac[SGPU_SE_CAC_ARRAY_SIZE];
	struct sgpu_direct_reg		regs[DIRECT_REGS_MAX_NUM];
};
#endif
