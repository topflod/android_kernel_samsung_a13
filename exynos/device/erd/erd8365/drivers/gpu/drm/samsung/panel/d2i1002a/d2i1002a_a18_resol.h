/*
 * linux/drivers/video/fbdev/exynos/panel/d2i1002a/d2i1002a_a18_resol.h
 *
 * Header file for Panel Driver
 *
 * Copyright (c) 2019 Samsung Electronics
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __D2I1002A_A18_RESOL_H__
#define __D2I1002A_A18_RESOL_H__

#include <dt-bindings/display/panel-display.h>
#include "../panel.h"
#include "d2i1002a.h"

enum {
	D2I1002A_A18_DISPLAY_MODE_1080x2340_120HS,
	D2I1002A_A18_DISPLAY_MODE_1080x2340_60HS,
	MAX_D2I1002A_A18_DISPLAY_MODE,
};

struct panel_vrr d2i1002a_a18_default_panel_vrr[] = {
	[D2I1002A_VRR_120HS] = {
		.fps = 120,
		.te_sw_skip_count = 0,
		.te_hw_skip_count = 0,
		.mode = VRR_HS_MODE,
	},
	[D2I1002A_VRR_60HS] = {
		.fps = 60,
		.te_sw_skip_count = 0,
		.te_hw_skip_count = 0,
		.mode = VRR_HS_MODE,
	},
};

static struct panel_vrr *d2i1002a_a18_default_vrrtbl[] = {
	&d2i1002a_a18_default_panel_vrr[D2I1002A_VRR_120HS],
	&d2i1002a_a18_default_panel_vrr[D2I1002A_VRR_60HS],
};

static struct panel_resol d2i1002a_a18_default_resol[] = {
	[D2I1002A_RESOL_1080x2340] = {
		.w = 1080,
		.h = 2340,
		.comp_type = PN_COMP_TYPE_DSC,
		.comp_param = {
			.dsc = {
				.slice_w = 540,
				.slice_h = 40,
			},
		},
		.available_vrr = d2i1002a_a18_default_vrrtbl,
		.nr_available_vrr = ARRAY_SIZE(d2i1002a_a18_default_vrrtbl),
	},
};

#if defined(CONFIG_USDM_PANEL_DISPLAY_MODE)
static struct common_panel_display_mode d2i1002a_a18_display_mode[] = {
	/* FHD */
	[D2I1002A_A18_DISPLAY_MODE_1080x2340_120HS] = {
		.name = PANEL_DISPLAY_MODE_1080x2340_120HS,
		.resol = &d2i1002a_a18_default_resol[D2I1002A_RESOL_1080x2340],
		.vrr = &d2i1002a_a18_default_panel_vrr[D2I1002A_VRR_120HS],
	},
	[D2I1002A_A18_DISPLAY_MODE_1080x2340_60HS] = {
		.name = PANEL_DISPLAY_MODE_1080x2340_60HS,
		.resol = &d2i1002a_a18_default_resol[D2I1002A_RESOL_1080x2340],
		.vrr = &d2i1002a_a18_default_panel_vrr[D2I1002A_VRR_60HS],
	},
};

static struct common_panel_display_mode *d2i1002a_a18_display_mode_array[] = {
	[D2I1002A_A18_DISPLAY_MODE_1080x2340_120HS] = &d2i1002a_a18_display_mode[D2I1002A_A18_DISPLAY_MODE_1080x2340_120HS],
	[D2I1002A_A18_DISPLAY_MODE_1080x2340_60HS] = &d2i1002a_a18_display_mode[D2I1002A_A18_DISPLAY_MODE_1080x2340_60HS],
};

static struct common_panel_display_modes d2i1002a_a18_display_modes = {
	.num_modes = ARRAY_SIZE(d2i1002a_a18_display_mode),
	.modes = (struct common_panel_display_mode **)&d2i1002a_a18_display_mode_array,
};
#endif /* CONFIG_USDM_PANEL_DISPLAY_MODE */
#endif /* __D2I1002A_A18_RESOL_H__ */
