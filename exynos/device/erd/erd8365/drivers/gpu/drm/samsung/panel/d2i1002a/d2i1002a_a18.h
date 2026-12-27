/*
 * linux/drivers/video/fbdev/exynos/panel/nt36672c_m33x_00/nt36672c_m33_00.h
 *
 * Header file for TFT_COMMON Dimming Driver
 *
 * Copyright (c) 2016 Samsung Electronics
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __D2I1002A_A18_H__
#define __D2I1002A_A18_H__
#include "../panel.h"
#include "../panel_drv.h"

#define D2I1002A_A18_BR_INDEX_PROPERTY ("d2i1002a_a18_br_index")
#define D2I1002A_A18_FIRST_BR_PROPERTY ("d2i1002a_a18_first_br_property")

#define D2I1002A_A18_MAX_NIGHT_MODE	(2)
#define D2I1002A_A18_MAX_NIGHT_LEVEL	(102)

enum {
	D2I1002A_A18_FIRST_BR_OFF = 0,
	D2I1002A_A18_FIRST_BR_ON,
	MAX_D2I1002A_A18_FIRST_BR
};

#endif /* __D2I1002A_A18_H__ */
