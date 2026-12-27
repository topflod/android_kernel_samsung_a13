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

#include "../comm/shub_comm.h"
#include "../sensormanager/shub_sensor.h"
#include "../sensormanager/shub_sensor_manager.h"
#include "../utility/shub_utility.h"
#include "lid_angle_fusion.h"

#include <linux/slab.h>

static void report_event_lid_angle_fusion(void)
{
	struct lid_angle_fusion *sensor_value =
	    (struct lid_angle_fusion *)(get_sensor_event(SENSOR_TYPE_LID_ANGLE_FUSION)->value);

	shub_info("lid_angle_fusion : mode %d angle %d", sensor_value->fusion_mode, sensor_value->angle);
}

static void print_lid_angle_fusion_debug(int type)
{
	struct shub_sensor *sensor = get_sensor(SENSOR_TYPE_LID_ANGLE_FUSION);
	struct sensor_event *event = &(sensor->last_event_buffer);
	struct lid_angle_fusion *sensor_value = (struct lid_angle_fusion *)(event->value);

	shub_infof("%s(%u) : %d, %d(%lld) (%ums, %dms)", sensor->name, SENSOR_TYPE_LID_ANGLE_FUSION,
		  sensor_value->fusion_mode, sensor_value->angle, event->timestamp, sensor->sampling_period,
		  sensor->max_report_latency);
}

static struct sensor_funcs lid_angle_fusion_funcs = {
	.report_event = report_event_lid_angle_fusion,
	.print_debug = print_lid_angle_fusion_debug,
};

int init_lid_angle_fusion(bool en)
{
	int ret = 0;
	struct shub_sensor *sensor = get_sensor(SENSOR_TYPE_LID_ANGLE_FUSION);
	int size = sizeof(struct lid_angle_fusion);

	if (!sensor)
		return 0;

	if (en) {
		ret = init_default_func(sensor, "lid_angle_fusion", size, size, size);
		sensor->funcs = &lid_angle_fusion_funcs;
	} else {
		destroy_default_func(sensor);
	}

	return ret;
}
