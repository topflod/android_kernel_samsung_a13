#include "../../pressure.h"
#include "../../../utility/shub_utility.h"
#include "../../../sensormanager/shub_sensor_type.h"
#include "../../../sensormanager/shub_sensor_manager.h"
#include "../../../sensormanager/shub_sensor.h"

#define STK71211_NAME	"STK71211"

static int init_pressure_stk71211(int type)
{
	struct pressure_data *data = (struct pressure_data *)(get_sensor(type)->data);

	shub_infof("");

	data->convert_coef = 4096;

	return 0;
}


struct sensor_chipset_init_funcs pressure_stk71211_func = {
	.init = init_pressure_stk71211,
};

struct sensor_chipset_init_funcs *get_pressure_stk71211_function_pointer(char *name)
{
	if (strcmp(name, STK71211_NAME) != 0)
		return NULL;

	return &pressure_stk71211_func;
}
