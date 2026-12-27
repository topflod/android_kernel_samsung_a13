#ifndef __SHUB_ACTIVE_GYRO_CAL_H__
#define __SHUB_ACTIVE_GYRO_CAL_H__

#include <linux/device.h>
#include <linux/types.h>

struct active_gyro_cal_event {
	s32 gyro_bias[3];
    float temperature;
} __attribute__((__packed__));

#endif /* _SHUB_MOVE_CONTEXT_ENHANCER_H_ */