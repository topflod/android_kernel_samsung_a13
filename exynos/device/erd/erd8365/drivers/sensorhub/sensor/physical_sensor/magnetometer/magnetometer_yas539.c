/*
 *  Copyright (C) 2020, Samsung Electronics Co. Ltd. All Rights Reserved.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 */

#include "../../../comm/shub_comm.h"
#include "../../../sensormanager/shub_sensor.h"
#include "../../../sensormanager/shub_sensor_manager.h"
#include "../../../utility/shub_utility.h"
#include "../../magnetometer.h"
#include "../../../sensorhub/shub_device.h"

#include <linux/delay.h>
#include <linux/of_gpio.h>
#include <linux/slab.h>

#define YAS539_NAME   "YAS539"

static int init_mag_yas539(int type)
{
	struct magnetometer_data *data = get_sensor(type)->data;

	data->mag_matrix_len = 18;
	data->cal_data_len = sizeof(struct calibration_data_yas539);

	return 0;
}

static void parse_dt_magnetometer_yas539(struct device *dev, int type)
{
	struct magnetometer_data *data = get_sensor(SENSOR_TYPE_GEOMAGNETIC_FIELD)->data;
	struct device_node *np = dev->of_node;
	int check_mst_gpio, check_nfc_gpio;
	int value_mst = 0, value_nfc = 0;

	if (of_property_read_u32(np, "mag-yas539-position", &data->position)) {
		data->position = 0;
		shub_errf("no mag-yas539-position, set as 0");
	}

	shub_infof("position[%d]", data->position);

	if (of_property_read_u16_array(np, "mag-yas539-array", (s16 *)data->mag_matrix, data->mag_matrix_len/2))
		shub_errf("no mag-yas539-array, set as 0");

	// check nfc/mst for mag matrix
	check_nfc_gpio = of_get_named_gpio(np, "mag-check-nfc", 0);
	if (check_nfc_gpio >= 0)
		value_nfc = gpio_get_value(check_nfc_gpio);

	check_mst_gpio = of_get_named_gpio(np, "mag-check-mst", 0);
	if (check_mst_gpio >= 0) {
		value_mst = gpio_get_value(check_mst_gpio);
		if (value_mst == 1) {
			shub_infof("mag matrix(%d %d) nfc/mst array", value_nfc, value_mst);
			if (of_property_read_u16_array(np, "mag-yas539-mst-array", (s16 *)data->mag_matrix,
						       data->mag_matrix_len/2))
				shub_errf("no mag-yas539-mst-array");
		} else if (value_nfc == 1) {
			shub_infof("mag matrix(%d %d) nfc only array", value_nfc, value_mst);
			if (of_property_read_u16_array(np, "mag-yas539-nfc-array", (s16 *)data->mag_matrix,
						       data->mag_matrix_len/2))
				shub_errf("no mag-yas539-nfc-array");
		}
	}
}

static void print_mag_cal_yas539(struct magnetometer_data *data)
{
	struct calibration_data_yas539 *cal_data = data->cal_data;

	shub_infof("offset_x=%d offset_y=%d offset_z=%d accuracy=%d",
		    cal_data->offset_x, cal_data->offset_y, cal_data->offset_z, cal_data->accuracy);

	if (get_foldable_type()) {
		struct calibration_data_yas539 *folding_cal_data = data->cal_data + data->cal_data_len/2;

		shub_infof("folding offset_x=%d offset_y=%d offset_z=%d accuracy=%d",
			    folding_cal_data->offset_x, folding_cal_data->offset_y,
			    folding_cal_data->offset_z, folding_cal_data->accuracy);
	}

}

struct magnetometer_chipset_funcs mag_yas539_funcs = {
	.print_mag_cal = print_mag_cal_yas539,
};

static void *get_magnetic_yas539_chipset_funcs(void)
{
	return &mag_yas539_funcs;
}

struct sensor_chipset_init_funcs magnetic_yas539_ops = {
	.init = init_mag_yas539,
	.parse_dt = parse_dt_magnetometer_yas539,
	.get_chipset_funcs = get_magnetic_yas539_chipset_funcs,
};

struct sensor_chipset_init_funcs *get_magnetic_yas539_function_pointer(char *name)
{
	if (strcmp(name, YAS539_NAME) != 0)
		return NULL;

	return &magnetic_yas539_ops;
}
