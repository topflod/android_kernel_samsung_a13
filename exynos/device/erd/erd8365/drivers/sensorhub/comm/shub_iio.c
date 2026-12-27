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

#include <linux/iio/iio.h>
#include <linux/iio/buffer.h>
#include <linux/iio/types.h>
#include <linux/slab.h>
#include <linux/version.h>
#if (KERNEL_VERSION(6, 6, 0) <= LINUX_VERSION_CODE)
#include <linux/iio/iio-opaque.h>
#define IIO_LOCK(indio_dev) &to_iio_dev_opaque(indio_dev)->mlock
#else
#define IIO_LOCK(indio_dev) &indio_dev->mlock
#endif

#include "../sensorhub/shub_device.h"
#include "../utility/shub_wakelock.h"
#include "../utility/shub_utility.h"
#include "../sensormanager/shub_sensor_type.h"
#include "../sensormanager/shub_sensor.h"
#include "../sensormanager/shub_sensor_manager.h"
#include "shub_kfifo_buf.h"
#include "shub_iio.h"

#if defined(CONFIG_SHUB_KUNIT)
#include <kunit/mock.h>
#define __mockable __weak
#define __visible_for_testing
#else
#define __mockable
#define __visible_for_testing static
#endif

#define WAKE_LOCK_TIMEOUT_MS    300
#define IIO_MAX_REPEAT_SIZE     255

struct event_buffer {
	int size;
    char data[];
};

struct iio_dev_info {
	char *name;
	int report_event_size;
};

static struct iio_dev_info shub_iio_infos[SENSOR_TYPE_LEGACY_MAX] = {
	[SENSOR_TYPE_ACCELEROMETER]                   = { "accelerometer_sensor",         6 },
	[SENSOR_TYPE_GEOMAGNETIC_FIELD]               = { "geomagnetic_sensor",          13 },
	[SENSOR_TYPE_GYROSCOPE]                       = { "gyro_sensor",                  6 },
	[SENSOR_TYPE_LIGHT]                           = { "light_sensor",                 4 },
	[SENSOR_TYPE_PRESSURE]                        = { "pressure_sensor",             14 },
	[SENSOR_TYPE_PROXIMITY]                       = { "proximity_sensor",             1 },
	[SENSOR_TYPE_PROXIMITY_RAW]                   = { "proximity_raw",               12 },
	[SENSOR_TYPE_ROTATION_VECTOR]                 = { "rotation_vector_sensor",      17 },
	[SENSOR_TYPE_MAGNETIC_FIELD_UNCALIBRATED]     = { "uncal_geomagnetic_sensor",    24 },
	[SENSOR_TYPE_GAME_ROTATION_VECTOR]            = { "game_rotation_vector_sensor", 17 },
	[SENSOR_TYPE_GYROSCOPE_UNCALIBRATED]          = { "uncal_gyro_sensor",           12 },
	[SENSOR_TYPE_SIGNIFICANT_MOTION]              = { "sig_motion_sensor",            1 },
	[SENSOR_TYPE_STEP_DETECTOR]                   = { "step_det_sensor",              1 },
	[SENSOR_TYPE_STEP_COUNTER]                    = { "step_cnt_sensor",             12 },
	[SENSOR_TYPE_TILT_DETECTOR]                   = { "tilt_detector",                1 },
	[SENSOR_TYPE_PICK_UP_GESTURE]                 = { "pickup_gesture",               1 },
	[SENSOR_TYPE_DEVICE_ORIENTATION]              = { "device_orientation",           1 },
	[SENSOR_TYPE_GEOMAGNETIC_POWER]               = { "geomagnetic_power",            6 },
	[SENSOR_TYPE_INTERRUPT_GYRO]                  = { "interrupt_gyro_sensor",        6 },
	[SENSOR_TYPE_SCONTEXT]                        = { "scontext_iio",                64 },
	[SENSOR_TYPE_SENSORHUB]                       = { "sensorhub_sensor",             3 },
	[SENSOR_TYPE_LIGHT_CCT]                       = { "light_cct_sensor",            14 },
	[SENSOR_TYPE_CALL_GESTURE]                    = { "call_gesture",                 1 },
	[SENSOR_TYPE_WAKE_UP_MOTION]                  = { "wake_up_motion",               1 },
	[SENSOR_TYPE_LIGHT_AUTOBRIGHTNESS]            = { "auto_brightness",             10 },
	[SENSOR_TYPE_VDIS_GYROSCOPE]                  = { "vdis_gyro_sensor",             6 },
	[SENSOR_TYPE_POCKET_MODE_LITE]                = { "pocket_mode_lite",             5 },
	[SENSOR_TYPE_POCKET_MODE]                     = { "pocket_mode",                 58 },
	[SENSOR_TYPE_POCKET_POS_MODE]                 = { "pocket_pos_mode",             15 },
	[SENSOR_TYPE_PROTOS_MOTION]                   = { "protos_motion",                1 },
	[SENSOR_TYPE_FLIP_COVER_DETECTOR]             = { "flip_cover_detector",         24 },
	[SENSOR_TYPE_ACCELEROMETER_UNCALIBRATED]      = { "uncal_accel_sensor",          12 },
	[SENSOR_TYPE_AOIS]                            = { "aois_sensor",                  0 },
	[SENSOR_TYPE_SUPER_STEADY_GYROSCOPE]          = { "super_steady_gyro_sensor",     6 },
	[SENSOR_TYPE_DEVICE_ORIENTATION_WU]           = { "device_orientation_wu",        1 },
	[SENSOR_TYPE_HUB_DEBUGGER]                    = { "hub_debugger",               256 },
	[SENSOR_TYPE_SAR_BACKOFF_MOTION]              = { "sar_backoff_motion",           1 },
	[SENSOR_TYPE_LIGHT_SEAMLESS]                  = { "light_seamless_sensor",        4 },
	[SENSOR_TYPE_LED_COVER_EVENT]                 = { "led_cover_event_sensor",       1 },
	[SENSOR_TYPE_LIGHT_IR]                        = { "light_ir_sensor",             24 },
	[SENSOR_TYPE_DROP_CLASSIFIER]                 = { "drop_classifier",             25 },
	[SENSOR_TYPE_SEQUENTIAL_STEP]                 = { "sequential_step",              4 },
	[SENSOR_TYPE_ACCELEROMETER_SUB]               = { "accelerometer_sub_sensor",     6 },
	[SENSOR_TYPE_ACCELEROMETER_UNCALIBRATED_SUB]  = { "uncal_accel_sub_sensor",      12 },
	[SENSOR_TYPE_GYROSCOPE_SUB]                   = { "gyro_sub_sensor",              6 },
	[SENSOR_TYPE_GYROSCOPE_UNCALIBRATED_SUB]      = { "uncal_gyro_sub_sensor",       12 },
	[SENSOR_TYPE_FOLDING_ANGLE]                   = { "folding_angle",                4 },
	[SENSOR_TYPE_LID_ANGLE_FUSION]                = { "lid_angle_fusion",            62 },
	[SENSOR_TYPE_HINGE_ANGLE]                     = { "hinge_angle",                  4 },
	[SENSOR_TYPE_FOLDING_STATE_LPM]               = { "folding_state_lpm",           38 },
	[SENSOR_TYPE_ANGLE_SENSOR_STATUS]             = { "angle_sensor_status",          1 },
	[SENSOR_TYPE_DEVICE_COMMON_INFO]              = { "device_common_info",           3 },
	[SENSOR_TYPE_SAR_FOLDING]                     = { "sar_folding",                  1 },
	[SENSOR_TYPE_BACK_TAP]                        = { "back_tap",                    25 },
	[SENSOR_TYPE_ACTIVE_GYRO_CAL]                 = { "active_gyro_cal",             16 },
};

static struct iio_dev *indio_devs[SENSOR_TYPE_LEGACY_MAX];
static const struct iio_info indio_info;

static struct iio_dev *get_iio_device(int type)
{
	if (type < 0 || type >= SENSOR_TYPE_LEGACY_MAX)
		return NULL;

	return indio_devs[type];
}

static void release_indio_dev(int type)
{
	if (type < 0 || type >= SENSOR_TYPE_LEGACY_MAX || !indio_devs[type])
		return;

	indio_devs[type] = NULL;
}

void remove_indio_dev(void)
{
	int i;

	for (i = 0; i < SENSOR_TYPE_LEGACY_MAX; i++) {
		release_indio_dev(i);
	}
}

static int devm_iio_channels_setup(struct device *dev, struct iio_dev *indio_dev,
				   int total_bytes)
{
	struct iio_chan_spec *channels;
	int num_channels;
	int repeat;
	int i;

	num_channels = DIV_ROUND_UP(total_bytes, IIO_MAX_REPEAT_SIZE);

	channels = devm_kzalloc(dev, sizeof(struct iio_chan_spec) * num_channels, GFP_KERNEL);
	if (!channels)
		return -ENOMEM;

	for (i = 0; i < num_channels; i++) {
		repeat = min(total_bytes, IIO_MAX_REPEAT_SIZE);
		total_bytes -= repeat;

		channels[i].type = IIO_TIMESTAMP;
		channels[i].indexed = 1;
		channels[i].channel = i;
		channels[i].scan_index = i;
		channels[i].scan_type.sign = 's';
		channels[i].scan_type.realbits = BITS_PER_BYTE;
		channels[i].scan_type.storagebits = BITS_PER_BYTE;
		channels[i].scan_type.repeat = repeat;
	}

	indio_dev->channels = channels;
	indio_dev->num_channels = num_channels;

	return 0;
}

/* this function should be called when sensor list of sensor manager is existed */
int __mockable initialize_indio_dev(struct device *dev)
{
	int i;

	for (i = 0; i < SENSOR_TYPE_LEGACY_MAX; i++) {
		struct iio_dev_info *info = &shub_iio_infos[i];
		struct iio_dev *indio_dev;
		int total_bytes;
		int ret;

		if (!info->name)
			continue;

		shub_infof("type : %d name : %s size : %d",
			   i, info->name, info->report_event_size);

		total_bytes = info->report_event_size + sizeof(u64);

		/* allocate iio device with priv for event_buffer */
		indio_dev = devm_iio_device_alloc(dev, sizeof(struct event_buffer) + total_bytes);
		if (!indio_dev) {
			shub_errf("fail to allocate memory for iio %s device", info->name);
			continue;
		}

		indio_dev->name = info->name;
		indio_dev->info = &indio_info;
		indio_dev->modes = INDIO_DIRECT_MODE;

		/* allocate & setup channels */
		ret = devm_iio_channels_setup(dev, indio_dev, total_bytes);
		if (ret) {
			shub_errf("failed to setup %s channels", info->name);
			continue;
		}

		/* allocate kfifo buffer and setup it to iio device */
		ret = devm_iio_kfifo_buffer_setup(dev, indio_dev, NULL, NULL);
		if (ret) {
			shub_errf("failed to configure %s buffer", info->name);
			continue;
		}

		ret = devm_iio_device_register(dev, indio_dev);
		if (ret) {
			shub_errf("fail to register %s device", info->name);
			continue;
		}

		indio_devs[i] = indio_dev;
		continue;
	}

	return 0;
}

void shub_report_sensordata(int type, u64 timestamp, char *data, int data_len)
{
	struct iio_dev *indio_dev = get_iio_device(type);
	struct shub_sensor *sensor = get_sensor(type);
	struct event_buffer *evt;

	if (!sensor || !indio_dev || !sensor->hal_sensor)
		return;

	evt = iio_priv(indio_dev);

	if (sensor->spec.is_wake_up)
		shub_wake_lock_timeout(WAKE_LOCK_TIMEOUT_MS);

	mutex_lock(IIO_LOCK(indio_dev));

	memcpy(evt->data, data, data_len);
	memcpy(evt->data + data_len, &timestamp, sizeof(timestamp));
	iio_push_to_buffers(indio_dev, evt->data);

	mutex_unlock(IIO_LOCK(indio_dev));
}

void remove_empty_dev(void)
{
	int i;

	for (i = 0; i < SENSOR_TYPE_LEGACY_MAX; i++) {
		struct shub_sensor *sensor = get_sensor(i);

		if (!sensor || !sensor->hal_sensor) {
			shub_infof("type %d", i);
			release_indio_dev(i);
		}
	}
}
