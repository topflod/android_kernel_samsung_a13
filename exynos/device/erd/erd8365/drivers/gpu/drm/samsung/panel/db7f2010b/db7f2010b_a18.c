/*
 * linux/drivers/video/fbdev/exynos/panel/tft_common/tft_common.c
 *
 * TFT_COMMON Dimming Driver
 *
 * Copyright (c) 2016 Samsung Electronics
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/of_gpio.h>
#include <video/mipi_display.h>
#include "../maptbl.h"
#include "../panel.h"
#include "../panel_debug.h"
#include "../panel_function.h"
#include "db7f2010b_a18_panel.h"
#include "db7f2010b_a18_ezop.h"

static struct panel_prop_enum_item db7f2010b_a18_osc_clk_enum_items[MAX_DB7F2010B_A18_OSC_CLK] = {
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_OSC_CLK_96_5),
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_OSC_CLK_94_5),
};

static struct panel_prop_enum_item db7f2010b_a18_osc_change_enum_items[MAX_DB7F2010B_A18_OSC_CHANGE] = {
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_OSC_UN_CHANGE),
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_OSC_CHANGE_DONE),
};

static int db7f2010b_a18_osc_clk_property_update(struct panel_property *prop)
{
	struct panel_device *panel = prop->panel;
	u32 osc_clk = panel_get_property_value(panel, PANEL_PROPERTY_OSC_FREQ);
	int index;

	switch (osc_clk) {
		case 96500:
			index = DB7F2010B_A18_OSC_CLK_96_5;
			break;
		case 94500:
			index = DB7F2010B_A18_OSC_CLK_94_5;
			break;
		default:
			panel_err("invalid dsi clock: %d, use default clk 96500\n", osc_clk);
			index = DB7F2010B_A18_OSC_CLK_96_5;
			break;
	}
	panel_info("osc clock: %d, index: %d\n", osc_clk, index);

	return panel_property_set_value(prop, index);
}


static int db7f2010b_a18_br_index_property_update(struct panel_property *prop)
{
	struct panel_device *panel = prop->panel;
	struct panel_bl_device *panel_bl = &panel->panel_bl;

	return panel_property_set_value(prop,
			get_brightness_pac_step_by_subdev_id(panel_bl,
				PANEL_BL_SUBDEV_TYPE_DISP, panel_bl->props.brightness));
}

static int db7f2010b_a18_first_br_property_update(struct panel_property *prop)
{
	struct panel_device *panel = prop->panel;
	struct panel_bl_device *panel_bl = &panel->panel_bl;

	int index;

	if (atomic_read(&panel_bl->props.brightness_non_zero_set_count) == 2)
		index = DB7F2010B_A18_FIRST_BR_ON;
	else
		index = DB7F2010B_A18_FIRST_BR_OFF;

	if (index == DB7F2010B_A18_FIRST_BR_ON)
		panel_info("first non-zero br!\n");

	return panel_property_set_value(prop, index);
}

#ifdef CONFIG_USDM_MDNIE
static int oled_mdnie_night_level_property_update(struct panel_property *prop)
{
	struct panel_device *panel = prop->panel;
	struct mdnie_info *mdnie = &panel->mdnie;

	return panel_property_set_value(prop, mdnie->props.night_level);
}
#endif

static struct panel_prop_enum_item db7f2010b_a18_first_br_enum_items[MAX_DB7F2010B_A18_FIRST_BR] = {
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_FIRST_BR_OFF),
	__PANEL_PROPERTY_ENUM_ITEM_INITIALIZER(DB7F2010B_A18_FIRST_BR_ON),
};

static struct panel_prop_list db7f2010b_a18_property_array[] = {
	__PANEL_PROPERTY_ENUM_INITIALIZER(DB7F2010B_A18_OSC_CHANGE_PROPERTY,
			DB7F2010B_A18_OSC_UN_CHANGE, db7f2010b_a18_osc_change_enum_items),
	__DIMEN_PROPERTY_ENUM_INITIALIZER(DB7F2010B_A18_OSC_CLK_PROPERTY,
			DB7F2010B_A18_OSC_CLK_96_5, db7f2010b_a18_osc_clk_enum_items,
			db7f2010b_a18_osc_clk_property_update),

	/* range property */
	__DIMEN_PROPERTY_RANGE_INITIALIZER(DB7F2010B_A18_BR_INDEX_PROPERTY,
			0, 0, DB7F2010B_A18_TOTAL_NR_LUMINANCE,
			db7f2010b_a18_br_index_property_update),
	__DIMEN_PROPERTY_ENUM_INITIALIZER(DB7F2010B_A18_FIRST_BR_PROP,
			DB7F2010B_A18_FIRST_BR_OFF, db7f2010b_a18_first_br_enum_items,
			db7f2010b_a18_first_br_property_update),

#ifdef CONFIG_USDM_MDNIE
	__DIMEN_PROPERTY_RANGE_INITIALIZER(OLED_MDNIE_NIGHT_LEVEL_PROPERTY,
			0, 0, DB7F2010B_A18_MAX_NIGHT_LEVEL,
			oled_mdnie_night_level_property_update),
#endif
};

static int __init db7f2010b_a18_panel_init(void)
{
	struct common_panel_info *cpi = &db7f2010b_a18_panel_info;
	db7f2010b_init(cpi);
	cpi->prop_lists[USDM_DRV_LEVEL_MODEL] = db7f2010b_a18_property_array;
	cpi->num_prop_lists[USDM_DRV_LEVEL_MODEL] = ARRAY_SIZE(db7f2010b_a18_property_array);
	cpi->ezop_json = EZOP_JSON_BUFFER;

	register_common_panel(&db7f2010b_a18_panel_info);

	return 0;
}

static void __exit db7f2010b_a18_panel_exit(void)
{
	deregister_common_panel(&db7f2010b_a18_panel_info);
}

module_init(db7f2010b_a18_panel_init);
module_exit(db7f2010b_a18_panel_exit);
MODULE_DESCRIPTION("Samsung Mobile Panel Driver");
MODULE_LICENSE("GPL");
