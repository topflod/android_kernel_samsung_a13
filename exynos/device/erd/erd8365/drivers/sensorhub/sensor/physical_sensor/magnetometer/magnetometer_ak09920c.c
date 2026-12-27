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

 #include <linux/delay.h>
 #include <linux/of_gpio.h>
 #include <linux/slab.h>

 #include "../../../comm/shub_comm.h"
 #include "../../../utility/shub_utility.h"
 #include "../../../sensormanager/shub_sensor.h"
 #include "../../../sensormanager/shub_sensor_manager.h"
 #include "../../flip_cover_detector.h"
 #include "../../magnetometer.h"
 #include "../../../sensorhub/shub_device.h"

 #define AK09920C_NAME	"AK09920C"

 static int init_mag_ak09920c(int type)
 {
	 struct magnetometer_data *data = get_sensor(type)->data;

	 data->mag_matrix_len = 27;
	 data->cal_data_len = sizeof(struct calibration_data_ak09920c);

	 return 0;
 }

 static void parse_dt_magnetometer_ak09920c(struct device *dev, int type)
 {
	 struct magnetometer_data *data = get_sensor(SENSOR_TYPE_GEOMAGNETIC_FIELD)->data;
	 struct device_node *np = dev->of_node;
	 int check_mst_gpio, check_nfc_gpio;
	 int value_mst = 0, value_nfc = 0;

	 shub_infof("");

	 if (of_property_read_u32(np, "mag-ak09920c-position", &data->position)) {
		 data->position = 0;
		 shub_errf("no mag-ak09920c-position, set as 0");
	 }

	 shub_infof("position[%d]", data->position);

	 shub_infof("matrix_len %d", data->mag_matrix_len);
	 if (of_property_read_u8_array(np, "mag-ak09920c-array", data->mag_matrix, data->mag_matrix_len))
		 shub_errf("no mag-ak09920c-array, set as 0");

	 // check nfc/mst for mag matrix
	 check_nfc_gpio = of_get_named_gpio(np, "mag-check-nfc", 0);
	 if (check_nfc_gpio >= 0)
		 value_nfc = gpio_get_value(check_nfc_gpio);

	 check_mst_gpio = of_get_named_gpio(np, "mag-check-mst", 0);
	 if (check_mst_gpio >= 0)
		 value_mst = gpio_get_value(check_mst_gpio);

	 if (value_mst == 1) {
		 shub_infof("mag matrix(%d %d) nfc/mst array", value_nfc, value_mst);
		 if (of_property_read_u8_array(np, "mag-ak09920c-mst-array", data->mag_matrix,
							 data->mag_matrix_len))
			 shub_errf("no mag-ak09920c-mst-array");
	 } else if (value_nfc == 1) {
		 shub_infof("mag matrix(%d %d) nfc only array", value_nfc, value_mst);
		 if (of_property_read_u8_array(np, "mag-ak09920c-nfc-array", data->mag_matrix,
							 data->mag_matrix_len))
			 shub_errf("no mag-ak09920c-nfc-array");
	 }

	 if (get_sensor(SENSOR_TYPE_FLIP_COVER_DETECTOR) && check_flip_cover_detector_supported()) {
		 if (of_property_read_u8_array(np, "mag-ak09920c-cover-array", data->cover_matrix, data->mag_matrix_len))
			 shub_errf("no mag-ak09920c-cover-array, set as 0");
	 }

	 if (of_property_read_u8_array(np, "mag-ak09920c-mpp-array", data->mpp_matrix, data->mag_matrix_len)) {
		 shub_errf("no mag-ak09920c-mpp-array, set as 0");
		 kfree_and_clear(data->mpp_matrix);
	 }

	 if (of_property_read_u8_array(np, "mag-ak09920c-mpp-flip-array", data->mpp_flip_matrix, data->mag_matrix_len)) {
		shub_errf("no mag-ak09920c-mpp-flip-array, set as 0");
		kfree_and_clear(data->mpp_flip_matrix);
	}

	 if (of_property_read_u8_array(np, "mag-ak09920c-flip-array", data->flip_matrix, data->mag_matrix_len)) {
		 shub_errf("no mag-ak09920c-flip-array, set as 0");
		 kfree_and_clear(data->flip_matrix);
	 }
 }

static void print_mag_cal_ak09920c(struct magnetometer_data *data)
{
	struct calibration_data_ak09920c *cal_data = data->cal_data;

	shub_infof("accuracy=%d, offset_x=%d offset_y=%d offset_z=%d, flucv_x=%d flucv_y=%d flucv_z=%d, base_x=%d base_y=%d base_z=%d",
		    cal_data->accuracy, cal_data->offset_x, cal_data->offset_y, cal_data->offset_z,
		    cal_data->flucv_x, cal_data->flucv_y, cal_data->flucv_z,
		    cal_data->base_x, cal_data->base_y, cal_data->base_z);

	if (get_foldable_type()) {
		struct calibration_data_ak09920c *folding_cal_data = data->cal_data + data->cal_data_len/2;

		shub_infof("folding accuracy=%d, offset_x=%d offset_y=%d offset_z=%d, flucv_x=%d flucv_y=%d flucv_z=%d, base_x=%d base_y=%d base_z=%d",
			    folding_cal_data->accuracy, folding_cal_data->offset_x, folding_cal_data->offset_y, folding_cal_data->offset_z,
			    folding_cal_data->flucv_x, folding_cal_data->flucv_y, folding_cal_data->flucv_z,
			    folding_cal_data->base_x, folding_cal_data->base_y, folding_cal_data->base_z);
	}

}

struct magnetometer_chipset_funcs mag_ak09920c_funcs = {
	.print_mag_cal = print_mag_cal_ak09920c,
};

static void *get_magnetic_ak09920c_chipset_funcs(void)
{
	return &mag_ak09920c_funcs;
}

struct sensor_chipset_init_funcs magnetometer_ak09920c_func = {
	.init = init_mag_ak09920c,
	.parse_dt = parse_dt_magnetometer_ak09920c,
	.get_chipset_funcs = get_magnetic_ak09920c_chipset_funcs,
};

struct sensor_chipset_init_funcs *get_magnetic_ak09920c_function_pointer(char *name)
{
	if (strcmp(name, AK09920C_NAME) != 0)
		return NULL;

	return &magnetometer_ak09920c_func;
}
