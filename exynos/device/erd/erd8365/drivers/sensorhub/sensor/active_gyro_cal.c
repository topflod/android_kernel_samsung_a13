#include <linux/of_gpio.h>
#include <linux/slab.h>

#include "../comm/shub_comm.h"
#include "../sensorhub/shub_device.h"
#include "../sensormanager/shub_sensor.h"
#include "../utility/shub_utility.h"
#include "../sensormanager/shub_sensor.h"
#include "../sensormanager/shub_sensor_manager.h"
#include "active_gyro_cal.h"


int init_active_gyro_cal(bool en)
{
	int ret = 0;
	struct shub_sensor *sensor = get_sensor(SENSOR_TYPE_ACTIVE_GYRO_CAL);

	if (!sensor)
		return 0;

	if (en) {
		ret = init_default_func(sensor, "active_gyro_cal", 16, 16, sizeof(struct active_gyro_cal_event));
	} else {
		destroy_default_func(sensor);
	}

	return ret;
}