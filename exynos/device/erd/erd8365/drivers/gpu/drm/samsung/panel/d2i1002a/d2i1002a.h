/*
 * linux/drivers/video/fbdev/exynos/panel/d2i1002a/d2i1002a.h
 *
 * Header file for D2I1002A Dimming Driver
 *
 * Copyright (c) 2016 Samsung Electronics
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __D2I1002A_H__
#define __D2I1002A_H__

#include <linux/types.h>
#include <linux/kernel.h>
#ifdef CONFIG_USDM_PANEL_DDI_FLASH
#include "../panel_poc.h"
#endif
#include "../panel_drv.h"
#include "../panel.h"
#include "../maptbl.h"
#include "oled_function.h"

/*
 * OFFSET ==> OFS means N-param - 1
 * <example>
 * XXX 1st param => D2I1002A_XXX_OFS (0)
 * XXX 2nd param => D2I1002A_XXX_OFS (1)
 * XXX 36th param => D2I1002A_XXX_OFS (35)
 */

#define D2I1002A_ADDR_OFS	(0)
#define D2I1002A_ADDR_LEN	(1)
#define D2I1002A_DATA_OFS	(D2I1002A_ADDR_OFS + D2I1002A_ADDR_LEN)

#define D2I1002A_DATE_REG			0xA1
#define D2I1002A_DATE_OFS			4
#define D2I1002A_DATE_LEN			(PANEL_DATE_LEN)

#define D2I1002A_COORDINATE_REG		0xA1
#define D2I1002A_COORDINATE_OFS		0
#define D2I1002A_COORDINATE_LEN		(PANEL_COORD_LEN)

#define D2I1002A_ID_REG				0x04
#define D2I1002A_ID_OFS				0
#define D2I1002A_ID_LEN				(PANEL_ID_LEN)

#define D2I1002A_CODE_REG			0xD6
#define D2I1002A_CODE_OFS			0
#define D2I1002A_CODE_LEN			5

#define D2I1002A_OCTA_ID_0_REG			0xA1
#define D2I1002A_OCTA_ID_0_OFS			11
#define D2I1002A_OCTA_ID_0_LEN			4

#define D2I1002A_OCTA_ID_1_REG			0xB7
#define D2I1002A_OCTA_ID_1_OFS			33
#define D2I1002A_OCTA_ID_1_LEN			10

#define D2I1002A_OCTA_ID_2_REG			0xB7
#define D2I1002A_OCTA_ID_2_OFS			43
#define D2I1002A_OCTA_ID_2_LEN			6

#define D2I1002A_OCTA_ID_LEN			(D2I1002A_OCTA_ID_0_LEN + D2I1002A_OCTA_ID_1_LEN + D2I1002A_OCTA_ID_2_LEN)

/* for panel dump */
#define D2I1002A_RDDPM_REG			0x0A
#define D2I1002A_RDDPM_OFS			0
#define D2I1002A_RDDPM_LEN			(PANEL_RDDPM_LEN)

#define D2I1002A_RDDSM_REG			0x0E
#define D2I1002A_RDDSM_OFS			0
#define D2I1002A_RDDSM_LEN			(PANEL_RDDSM_LEN)

#define D2I1002A_ERR_REG				0xE6
#define D2I1002A_ERR_OFS				0
#define D2I1002A_ERR_LEN				5

#define D2I1002A_ERR_FG_REG			0xEE
#define D2I1002A_ERR_FG_OFS			0
#define D2I1002A_ERR_FG_LEN			1

#define D2I1002A_DSI_ERR_REG			0x05
#define D2I1002A_DSI_ERR_OFS			0
#define D2I1002A_DSI_ERR_LEN			1

#define D2I1002A_SELF_DIAG_REG			0x0F
#define D2I1002A_SELF_DIAG_OFS			0
#define D2I1002A_SELF_DIAG_LEN			1

#define D2I1002A_SELF_MASK_CRC_REG		0xFB
#define D2I1002A_SELF_MASK_CRC_OFS		4
#define D2I1002A_SELF_MASK_CRC_LEN		2

#define D2I1002A_SELF_MASK_CHECKSUM_REG		0x7F
#define D2I1002A_SELF_MASK_CHECKSUM_OFS	1
#define D2I1002A_SELF_MASK_CHECKSUM_LEN		4


#ifdef CONFIG_USDM_DDI_CMDLOG
#define D2I1002A_CMDLOG_REG			0x9C
#define D2I1002A_CMDLOG_OFS			0
#define D2I1002A_CMDLOG_LEN			0x80
#endif

#ifdef CONFIG_USDM_PANEL_FREQ_HOP
#define D2I1002A_MAX_MIPI_FREQ			3
#define D2I1002A_DEFAULT_MIPI_FREQ		0
#endif

#ifdef CONFIG_USDM_FACTORY_CCD_TEST
#define D2I1002A_CCD_STATE_REG				0xE7
#define D2I1002A_CCD_STATE_OFS				0
#define D2I1002A_CCD_STATE_LEN				1
#define D2I1002A_CCD_STATE_PASS_LIST_LEN				2
#endif

enum d2i1002a_function {
	D2I1002A_MAPTBL_INIT_GAMMA_MODE2_BRT,
	D2I1002A_MAPTBL_GETIDX_HBM_TRANSITION,
	D2I1002A_MAPTBL_GETIDX_NORMAL_HBM_TRANSITION,
	D2I1002A_MAPTBL_GETIDX_SMOOTH_TRANSITION,
	D2I1002A_MAPTBL_GETIDX_ACL_OPR,
	D2I1002A_MAPTBL_GETIDX_HBM_ONOFF,
	D2I1002A_MAPTBL_GETIDX_ACL_ONOFF,
	D2I1002A_MAPTBL_GETIDX_ACL_DIM_ONOFF,
	D2I1002A_MAPTBL_INIT_LPM_BRT,
	D2I1002A_MAPTBL_GETIDX_LPM_BRT,
	D2I1002A_MAPTBL_GETIDX_IRC_MODE,
#if defined(CONFIG_USDM_FACTORY) && defined(CONFIG_USDM_FACTORY_FAST_DISCHARGE)
	D2I1002A_MAPTBL_GETIDX_FAST_DISCHARGE,
#endif
	D2I1002A_MAPTBL_GETIDX_VRR_FPS,
	D2I1002A_MAPTBL_GETIDX_VRR,
	MAX_D2I1002A_FUNCTION,
};

extern struct pnobj_func d2i1002a_function_table[MAX_D2I1002A_FUNCTION];

#undef DDI_FUNC
#define DDI_FUNC(_index) (d2i1002a_function_table[_index])

#ifdef CONFIG_USDM_PANEL_FREQ_HOP
enum {
	D2I1002A_OSC_DEFAULT,
	MAX_D2I1002A_OSC,
};
#endif


enum {
	GAMMA_MAPTBL,
	GAMMA_MODE2_MAPTBL,
	AOR_MAPTBL,
	TSET_MAPTBL,
	ACL_ONOFF_MAPTBL,
	ACL_FRAME_AVG_MAPTBL,
	ACL_START_POINT_MAPTBL,
	ACL_DIM_SPEED_MAPTBL,
	ACL_OPR_MAPTBL,
	FPS_MAPTBL_1,
	FPS_MAPTBL_2,
	FPS_MAPTBL_3,
	FPS_MAPTBL_4,
	DIMMING_SPEED,
	LPM_NIT_MAPTBL,
	LPM_MODE_MAPTBL,
	LPM_EXIT_NIT_MAPTBL,
	HBM_ONOFF_MAPTBL,
#if defined(CONFIG_USDM_FACTORY) && defined(CONFIG_USDM_FACTORY_FAST_DISCHARGE)
	FAST_DISCHARGE_MAPTBL,
#endif
	SET_FFC_MAPTBL,
	SET_FFC_MAPTBL_2,
	IRC_MODE_MAPTBL,
	MAX_MAPTBL,
};

enum {
#ifdef CONFIG_USDM_PANEL_COPR
	READ_COPR_SPI,
	READ_COPR_DSI,
#endif
	READ_ID,
	READ_COORDINATE,
	READ_CODE,
	READ_ELVSS,
	READ_ELVSS_TEMP_0,
	READ_ELVSS_TEMP_1,
	READ_MTP,
	READ_DATE,
	READ_OCTA_ID_0,
	READ_OCTA_ID_1,
	READ_OCTA_ID_2,
	READ_IRC,
	READ_RDDPM,
	READ_RDDSM,
	READ_ERR,
	READ_ERR_FG,
	READ_DSI_ERR,
	READ_SELF_DIAG,
	READ_SELF_MASK_CRC,
	READ_SELF_MASK_CHECKSUM,
#ifdef CONFIG_USDM_POC_SPI
	READ_POC_SPI_READ,
	READ_POC_SPI_STATUS1,
	READ_POC_SPI_STATUS2,
#endif
#ifdef CONFIG_USDM_PANEL_POC_FLASH
	READ_POC_MCA_CHKSUM,
#endif
#ifdef CONFIG_USDM_DDI_CMDLOG
	READ_CMDLOG,
#endif
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
	READ_CCD_STATE,
#endif
#ifdef CONFIG_SUPPORT_GRAYSPOT_TEST
	READ_GRAYSPOT_CAL,
#endif
	MAX_READTBL,
};

enum {
#ifdef CONFIG_USDM_PANEL_COPR
	RES_COPR_SPI,
	RES_COPR_DSI,
#endif
	RES_ID,
	RES_COORDINATE,
	RES_CODE,
	RES_ELVSS,
	RES_ELVSS_TEMP_0,
	RES_ELVSS_TEMP_1,
	RES_MTP,
	RES_DATE,
	RES_OCTA_ID,
	/* RES_CHIP_ID, */
	/* for brightness debugging */
	RES_IRC,
	RES_RDDPM,
	RES_RDDSM,
	RES_ERR,
	RES_ERR_FG,
	RES_DSI_ERR,
	RES_SELF_DIAG,
#ifdef CONFIG_USDM_DDI_CMDLOG
	RES_CMDLOG,
#endif
#ifdef CONFIG_USDM_POC_SPI
	RES_POC_SPI_READ,
	RES_POC_SPI_STATUS1,
	RES_POC_SPI_STATUS2,
#endif
#ifdef CONFIG_USDM_PANEL_POC_FLASH
	RES_POC_MCA_CHKSUM,
#endif
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
	RES_CCD_STATE,
	RES_CCD_CHKSUM_PASS_LIST,
#endif
#ifdef CONFIG_SUPPORT_GRAYSPOT_TEST
	RES_GRAYSPOT_CAL,
#endif
	RES_SELF_MASK_CRC,
	RES_SELF_MASK_CHECKSUM,
	MAX_RESTBL
};

enum {
	HLPM_ON_LOW,
	HLPM_ON,
	MAX_HLPM_ON
};


enum {
	D2I1002A_VRR_FPS_120,
	D2I1002A_VRR_FPS_90,
	D2I1002A_VRR_FPS_60,
	MAX_D2I1002A_VRR_FPS,
};


enum {
	D2I1002A_SMOOTH_DIMMING_OFF,
	D2I1002A_SMOOTH_DIMMING_ON,
	MAX_D2I1002A_SMOOTH_DIMMING,
};

enum {
	D2I1002A_NORMAL_HBM_TRANSITION_NORMAL_TO_NORMAL,
	D2I1002A_NORMAL_HBM_TRANSITION_NORMAL_TO_HBM,
	D2I1002A_NORMAL_HBM_TRANSITION_HBM_TO_NORMAL,
	D2I1002A_NORMAL_HBM_TRANSITION_HBM_TO_HBM,
	MAX_D2I1002A_NORMAL_HBM_TRANSITION,
};

#define D2I1002A_VRR_FPS_PROPERTY ("d2i1002a_vrr_fps")
#define D2I1002A_NORMAL_HBM_TRANSITION_PROPERTY ("d2i1002a_normal_hbm_transition")

static u8 D2I1002A_ID[D2I1002A_ID_LEN];
static u8 D2I1002A_COORDINATE[D2I1002A_COORDINATE_LEN];
static u8 D2I1002A_CODE[D2I1002A_CODE_LEN];
static u8 D2I1002A_DATE[D2I1002A_DATE_LEN];
static u8 D2I1002A_OCTA_ID[D2I1002A_OCTA_ID_LEN];
/* for brightness debugging */
static u8 D2I1002A_RDDPM[D2I1002A_RDDPM_LEN];
static u8 D2I1002A_RDDSM[D2I1002A_RDDSM_LEN];
static u8 D2I1002A_ERR[D2I1002A_ERR_LEN];
static u8 D2I1002A_ERR_FG[D2I1002A_ERR_FG_LEN];
static u8 D2I1002A_DSI_ERR[D2I1002A_DSI_ERR_LEN];
static u8 D2I1002A_SELF_DIAG[D2I1002A_SELF_DIAG_LEN];
static u8 D2I1002A_SELF_MASK_CRC[D2I1002A_SELF_MASK_CRC_LEN];
static u8 D2I1002A_SELF_MASK_CHECKSUM[D2I1002A_SELF_MASK_CHECKSUM_LEN];
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
static u8 D2I1002A_CCD_STATE[D2I1002A_CCD_STATE_LEN];
static u8 D2I1002A_CCD_CHKSUM_PASS_LIST[D2I1002A_CCD_STATE_PASS_LIST_LEN] = { 0x20, 0x00, };
#endif

static struct rdinfo d2i1002a_rditbl[MAX_READTBL] = {
	[READ_ID] = RDINFO_INIT(id, DSI_PKT_TYPE_RD, D2I1002A_ID_REG, D2I1002A_ID_OFS, D2I1002A_ID_LEN),
	[READ_COORDINATE] = RDINFO_INIT(coordinate, DSI_PKT_TYPE_RD, D2I1002A_COORDINATE_REG, D2I1002A_COORDINATE_OFS, D2I1002A_COORDINATE_LEN),
	[READ_CODE] = RDINFO_INIT(code, DSI_PKT_TYPE_RD, D2I1002A_CODE_REG, D2I1002A_CODE_OFS, D2I1002A_CODE_LEN),
	[READ_DATE] = RDINFO_INIT(date, DSI_PKT_TYPE_RD, D2I1002A_DATE_REG, D2I1002A_DATE_OFS, D2I1002A_DATE_LEN),
	[READ_OCTA_ID_0] = RDINFO_INIT(octa_id1, DSI_PKT_TYPE_RD, D2I1002A_OCTA_ID_0_REG, D2I1002A_OCTA_ID_0_OFS, D2I1002A_OCTA_ID_0_LEN),
	[READ_OCTA_ID_1] = RDINFO_INIT(octa_id2, DSI_PKT_TYPE_RD, D2I1002A_OCTA_ID_1_REG, D2I1002A_OCTA_ID_1_OFS, D2I1002A_OCTA_ID_1_LEN),
	[READ_OCTA_ID_2] = RDINFO_INIT(octa_id3, DSI_PKT_TYPE_RD, D2I1002A_OCTA_ID_2_REG, D2I1002A_OCTA_ID_2_OFS, D2I1002A_OCTA_ID_2_LEN),
	[READ_RDDPM] = RDINFO_INIT(rddpm, DSI_PKT_TYPE_RD, D2I1002A_RDDPM_REG, D2I1002A_RDDPM_OFS, D2I1002A_RDDPM_LEN),
	[READ_RDDSM] = RDINFO_INIT(rddsm, DSI_PKT_TYPE_RD, D2I1002A_RDDSM_REG, D2I1002A_RDDSM_OFS, D2I1002A_RDDSM_LEN),
	[READ_ERR] = RDINFO_INIT(err, DSI_PKT_TYPE_RD, D2I1002A_ERR_REG, D2I1002A_ERR_OFS, D2I1002A_ERR_LEN),
	[READ_ERR_FG] = RDINFO_INIT(err_fg, DSI_PKT_TYPE_RD, D2I1002A_ERR_FG_REG, D2I1002A_ERR_FG_OFS, D2I1002A_ERR_FG_LEN),
	[READ_DSI_ERR] = RDINFO_INIT(dsi_err, DSI_PKT_TYPE_RD, D2I1002A_DSI_ERR_REG, D2I1002A_DSI_ERR_OFS, D2I1002A_DSI_ERR_LEN),
	[READ_SELF_DIAG] = RDINFO_INIT(self_diag, DSI_PKT_TYPE_RD, D2I1002A_SELF_DIAG_REG, D2I1002A_SELF_DIAG_OFS, D2I1002A_SELF_DIAG_LEN),
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
	[READ_CCD_STATE] = RDINFO_INIT(ccd_state, DSI_PKT_TYPE_RD, D2I1002A_CCD_STATE_REG, D2I1002A_CCD_STATE_OFS, D2I1002A_CCD_STATE_LEN),
#endif
};

static DEFINE_RESUI(id, &d2i1002a_rditbl[READ_ID], 0);
static DEFINE_RESUI(coordinate, &d2i1002a_rditbl[READ_COORDINATE], 0);
static DEFINE_RESUI(code, &d2i1002a_rditbl[READ_CODE], 0);
static DEFINE_RESUI(elvss, &d2i1002a_rditbl[READ_ELVSS], 0);
static DEFINE_RESUI(mtp, &d2i1002a_rditbl[READ_MTP], 0);
static DEFINE_RESUI(date, &d2i1002a_rditbl[READ_DATE], 0);
static DECLARE_RESUI(octa_id) = {
	{ .rditbl = &d2i1002a_rditbl[READ_OCTA_ID_0], .offset = 0 },
	{ .rditbl = &d2i1002a_rditbl[READ_OCTA_ID_1], .offset = 4 },
	{ .rditbl = &d2i1002a_rditbl[READ_OCTA_ID_2], .offset = 14 },
};

/* for brightness debugging */
static DEFINE_RESUI(rddpm, &d2i1002a_rditbl[READ_RDDPM], 0);
static DEFINE_RESUI(rddsm, &d2i1002a_rditbl[READ_RDDSM], 0);
static DEFINE_RESUI(err, &d2i1002a_rditbl[READ_ERR], 0);
static DEFINE_RESUI(err_fg, &d2i1002a_rditbl[READ_ERR_FG], 0);
static DEFINE_RESUI(dsi_err, &d2i1002a_rditbl[READ_DSI_ERR], 0);
static DEFINE_RESUI(self_diag, &d2i1002a_rditbl[READ_SELF_DIAG], 0);
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
static DEFINE_RESUI(ccd_state, &d2i1002a_rditbl[READ_CCD_STATE], 0);
#endif

static struct resinfo d2i1002a_restbl[MAX_RESTBL] = {
	[RES_ID] = RESINFO_INIT(id, D2I1002A_ID, RESUI(id)),
	[RES_COORDINATE] = RESINFO_INIT(coordinate, D2I1002A_COORDINATE, RESUI(coordinate)),
	[RES_CODE] = RESINFO_INIT(code, D2I1002A_CODE, RESUI(code)),
	[RES_DATE] = RESINFO_INIT(date, D2I1002A_DATE, RESUI(date)),
	[RES_OCTA_ID] = RESINFO_INIT(octa_id, D2I1002A_OCTA_ID, RESUI(octa_id)),
	[RES_RDDPM] = RESINFO_INIT(rddpm, D2I1002A_RDDPM, RESUI(rddpm)),
	[RES_RDDSM] = RESINFO_INIT(rddsm, D2I1002A_RDDSM, RESUI(rddsm)),
	[RES_ERR] = RESINFO_INIT(err, D2I1002A_ERR, RESUI(err)),
	[RES_ERR_FG] = RESINFO_INIT(err_fg, D2I1002A_ERR_FG, RESUI(err_fg)),
	[RES_DSI_ERR] = RESINFO_INIT(dsi_err, D2I1002A_DSI_ERR, RESUI(dsi_err)),
	[RES_SELF_DIAG] = RESINFO_INIT(self_diag, D2I1002A_SELF_DIAG, RESUI(self_diag)),
#ifdef CONFIG_USDM_FACTORY_CCD_TEST
	[RES_CCD_STATE] = RESINFO_INIT(ccd_state, D2I1002A_CCD_STATE, RESUI(ccd_state)),
	[RES_CCD_CHKSUM_PASS_LIST] = RESINFO_IMMUTABLE_INIT(ccd_chksum_pass_list, D2I1002A_CCD_CHKSUM_PASS_LIST),
#endif
};

enum {
	DUMP_RDDPM = 0,
	DUMP_RDDPM_SLEEP_IN,
	DUMP_RDDSM,
	DUMP_ERR,
	DUMP_ERR_FG,
	DUMP_DSI_ERR,
	DUMP_SELF_DIAG,
	DUMP_SELF_MASK_CRC,
	DUMP_SELF_MASK_CHECKSUM,
#ifdef CONFIG_USDM_DDI_CMDLOG
	DUMP_CMDLOG,
#endif
	MAX_DUMP_SIZE,
};

/* TODO: check dump log */
static struct dump_expect rddpm_after_display_on_expects[] = {
	{ .offset = 0, .mask = 0x80, .value = 0x80, .msg = "Booster Mode : OFF(NG)" },
	{ .offset = 0, .mask = 0x40, .value = 0x00, .msg = "Idle Mode : ON(NG)" },
	{ .offset = 0, .mask = 0x10, .value = 0x10, .msg = "Sleep Mode : IN(NG)" },
	{ .offset = 0, .mask = 0x08, .value = 0x08, .msg = "Normal Mode : SLEEP(NG)" },
	{ .offset = 0, .mask = 0x04, .value = 0x04, .msg = "Display Mode : OFF(NG)" },
};

static struct dump_expect rddpm_before_sleep_in_expects[] = {
	{ .offset = 0, .mask = 0x80, .value = 0x80, .msg = "Booster Mode : OFF(NG)" },
	{ .offset = 0, .mask = 0x40, .value = 0x00, .msg = "Idle Mode : ON(NG)" },
	{ .offset = 0, .mask = 0x10, .value = 0x10, .msg = "Sleep Mode : IN(NG)" },
	{ .offset = 0, .mask = 0x08, .value = 0x08, .msg = "Normal Mode : SLEEP(NG)" },
	{ .offset = 0, .mask = 0x04, .value = 0x00, .msg = "Display Mode : ON(NG)" },
};

static struct dump_expect rddsm_expects[] = {
	{ .offset = 0, .mask = 0xFF, .value = 0x80, .msg = "TE Mode : OFF(NG)" },
};

static struct dump_expect dsi_err_expects[] = {
	{ .offset = 0, .mask = 0x80, .value = 0x00, .msg = "DSI Protocol Violation" },
	{ .offset = 0, .mask = 0x40, .value = 0x00, .msg = "Data P Lane Contention Detetion" },
	{ .offset = 0, .mask = 0x20, .value = 0x00, .msg = "Invalid Transmission Length" },
	{ .offset = 0, .mask = 0x10, .value = 0x00, .msg = "DSI VC ID Invalid" },
	{ .offset = 0, .mask = 0x08, .value = 0x00, .msg = "DSI Data Type Not Recognized" },
	{ .offset = 0, .mask = 0x04, .value = 0x00, .msg = "Checksum Error" },
	{ .offset = 0, .mask = 0x02, .value = 0x00, .msg = "ECC Error, multi-bit (detected, not corrected)" },
	{ .offset = 0, .mask = 0x01, .value = 0x00, .msg = "ECC Error, single-bit (detected and corrected)" },
	{ .offset = 1, .mask = 0x80, .value = 0x00, .msg = "Data Lane Contention Detection" },
	{ .offset = 1, .mask = 0x40, .value = 0x00, .msg = "False Control Error" },
	{ .offset = 1, .mask = 0x20, .value = 0x00, .msg = "HS RX Timeout" },
	{ .offset = 1, .mask = 0x10, .value = 0x00, .msg = "Low-Power Transmit Sync Error" },
	{ .offset = 1, .mask = 0x08, .value = 0x00, .msg = "Escape Mode Entry Command Error" },
	{ .offset = 1, .mask = 0x04, .value = 0x00, .msg = "EoT Sync Error" },
	{ .offset = 1, .mask = 0x02, .value = 0x00, .msg = "SoT Sync Error" },
	{ .offset = 1, .mask = 0x01, .value = 0x00, .msg = "SoT Error" },
	{ .offset = 2, .mask = 0xFF, .value = 0x00, .msg = "CRC Error Count" },
	{ .offset = 3, .mask = 0xFF, .value = 0x00, .msg = "CRC Error Count" },
	{ .offset = 4, .mask = 0xFF, .value = 0x00, .msg = "CRC Error Count" },
};

static struct dump_expect err_fg_expects[] = {
	{ .offset = 0, .mask = 0x40, .value = 0x00, .msg = "VLIN1 Error" },
	{ .offset = 0, .mask = 0x04, .value = 0x00, .msg = "VLOUT3 Error" },
	{ .offset = 0, .mask = 0x08, .value = 0x00, .msg = "ELVDD Error" },
};

static struct dump_expect dsie_cnt_expects[] = {
	{ .offset = 0, .mask = 0xFF, .value = 0x00, .msg = "DSI Error Count" },
};

static struct dump_expect self_diag_expects[] = {
	{ .offset = 0, .mask = 0x40, .value = 0x40, .msg = "Panel Boosting Error" },
};

#ifdef CONFIG_USDM_DDI_CMDLOG
static struct dump_expect cmdlog_expects[] = {
};
#endif

static struct dumpinfo d2i1002a_dmptbl[MAX_DUMP_SIZE] = {
	[DUMP_RDDPM] = DUMPINFO_INIT_V2(rddpm, &d2i1002a_restbl[RES_RDDPM], &OLED_FUNC(OLED_DUMP_SHOW_RDDPM), rddpm_after_display_on_expects),
	[DUMP_RDDPM_SLEEP_IN] = DUMPINFO_INIT_V2(rddpm_sleep_in, &d2i1002a_restbl[RES_RDDPM], &OLED_FUNC(OLED_DUMP_SHOW_RDDPM_BEFORE_SLEEP_IN), rddpm_before_sleep_in_expects),
	[DUMP_RDDSM] = DUMPINFO_INIT_V2(rddsm, &d2i1002a_restbl[RES_RDDSM], &OLED_FUNC(OLED_DUMP_SHOW_RDDSM), rddsm_expects),
	[DUMP_ERR] = DUMPINFO_INIT_V2(err, &d2i1002a_restbl[RES_ERR], &OLED_FUNC(OLED_DUMP_SHOW_ERR), dsi_err_expects),
	[DUMP_ERR_FG] = DUMPINFO_INIT_V2(err_fg, &d2i1002a_restbl[RES_ERR_FG], &OLED_FUNC(OLED_DUMP_SHOW_ERR_FG), err_fg_expects),
	[DUMP_DSI_ERR] = DUMPINFO_INIT_V2(dsi_err, &d2i1002a_restbl[RES_DSI_ERR], &OLED_FUNC(OLED_DUMP_SHOW_DSI_ERR), dsie_cnt_expects),
	[DUMP_SELF_DIAG] = DUMPINFO_INIT_V2(self_diag, &d2i1002a_restbl[RES_SELF_DIAG], &OLED_FUNC(OLED_DUMP_SHOW_SELF_DIAG), self_diag_expects),
#ifdef CONFIG_USDM_DDI_CMDLOG
	[DUMP_CMDLOG] = DUMPINFO_INIT_V2(cmdlog, &d2i1002a_restbl[RES_CMDLOG], &OLED_FUNC(OLED_DUMP_SHOW_CMDLOG), cmdlog_expects),
#endif
};

/* Variable Refresh Rate */
enum {
	D2I1002A_VRR_MODE_NS,
	D2I1002A_VRR_MODE_HS,
	MAX_D2I1002A_VRR_MODE,
};

enum {
	D2I1002A_VRR_120HS,
	D2I1002A_VRR_90HS,
	D2I1002A_VRR_60HS,
	MAX_D2I1002A_VRR,
};

enum {
	D2I1002A_RESOL_1080x2340
};

enum {
	D2I1002A_RESOL_1080x2400
};

enum {
	D2I1002A_VRR_KEY_REFRESH_RATE,
	D2I1002A_VRR_KEY_REFRESH_MODE,
	D2I1002A_VRR_KEY_TE_SW_SKIP_COUNT,
	D2I1002A_VRR_KEY_TE_HW_SKIP_COUNT,
	MAX_D2I1002A_VRR_KEY,
};

static u32 D2I1002A_VRR_FPS[MAX_D2I1002A_VRR][MAX_D2I1002A_VRR_KEY] = {
	[D2I1002A_VRR_120HS] = { 120, VRR_HS_MODE, 0, 0 },
	[D2I1002A_VRR_90HS] = { 90, VRR_HS_MODE, 0, 0 },
	[D2I1002A_VRR_60HS] = { 60, VRR_HS_MODE, 0, 0 },
};

enum {
	D2I1002A_ACL_DIM_OFF,
	D2I1002A_ACL_DIM_ON,
	MAX_D2I1002A_ACL_DIM,
};

/* use according to adaptive_control sysfs */
enum {
	D2I1002A_ACL_OPR_0,
	D2I1002A_ACL_OPR_1,
	D2I1002A_ACL_OPR_2,
	D2I1002A_ACL_OPR_3,
	MAX_D2I1002A_ACL_OPR
};

//#define D2I1002A_TSET_PROPERTY ("d2i1002a_tset")
#define D2I1002A_ACL_DIM_PROPERTY ("d2i1002a_acl_dim")
#define D2I1002A_ACL_OPR_PROPERTY ("d2i1002a_acl_opr")
#define D2I1002A_VRR_PROPERTY ("d2i1002a_vrr")
#define D2I1002A_VRR_MODE_PROPERTY ("d2i1002a_vrr_mode")

int d2i1002a_get_octa_id(struct panel_device *panel, void *buf);
int d2i1002a_get_cell_id(struct panel_device *panel, void *buf);
int d2i1002a_get_manufacture_code(struct panel_device *panel, void *buf);
int d2i1002a_get_manufacture_date(struct panel_device *panel, void *buf);
int d2i1002a_init(struct common_panel_info *cpi);

#endif /* __D2I1002A_H__ */
