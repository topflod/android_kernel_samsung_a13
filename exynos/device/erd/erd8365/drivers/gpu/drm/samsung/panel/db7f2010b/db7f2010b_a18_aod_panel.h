/*
 * linux/drivers/video/fbdev/exynos/panel/db7f2010b/db7f2010b_a18_aod_panel.h
 *
 * Header file for AOD Driver
 *
 * Copyright (c) 2016 Samsung Electronics
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __DB7F2010B_A18_AOD_PANEL_H__
#define __DB7F2010B_A18_AOD_PANEL_H__

#include "oled_common_aod.h"
#include "db7f2010b_a18_self_mask_img.h"
#include "db7f2010b_aod.h"

/* DEPRECATED: Please check "self_mask_crc_expects" */
#define DB7F2010B_A18_SELF_MASK_VALID_CRC_1 (0x35)
#define DB7F2010B_A18_SELF_MASK_VALID_CRC_2 (0xF6)

static u8 db7f2010b_a18_self_mask_crc[] = {
	DB7F2010B_A18_SELF_MASK_VALID_CRC_1,
	DB7F2010B_A18_SELF_MASK_VALID_CRC_2,
};

static struct aod_tune db7f2010b_a18_aod = {
	.name = "db7f2010b_a18_aod",
	.self_mask_en = true,
	.self_mask_crc = db7f2010b_a18_self_mask_crc,
	.self_mask_crc_len = ARRAY_SIZE(db7f2010b_a18_self_mask_crc),
};
#endif
