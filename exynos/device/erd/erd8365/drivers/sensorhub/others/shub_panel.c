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

#include "../utility/shub_utility.h"
#include "../comm/shub_comm.h"
#include "../sensor/light.h"
#include "../sensorhub/shub_device.h"
#include "../sensormanager/shub_sensor_type.h"
#include "../utility/shub_file_manager.h"
#include "shub_panel.h"
#include <linux/string.h>
#include <linux/notifier.h>
#include <linux/of_gpio.h>
#include <linux/version.h>

#if IS_ENABLED(CONFIG_SEC_PANEL_NOTIFIER_V2) && IS_ENABLED(CONFIG_SHUB_PANEL_NOTIFY)
#include <linux/sec_panel_notifier_v2.h>
#include "../sensor/light.h"
#include "../sensormanager/shub_sensor.h"
#include "../sensormanager/shub_sensor_type.h"
#include "../sensormanager/shub_sensor_manager.h"

#define PANEL_MAX (2)

static struct panel_event_bl_data panel_event_bl[PANEL_MAX];
static struct panel_event_dms_data panel_event_dms[PANEL_MAX];
static int panel_screen_mode[PANEL_MAX];
static u8 copr_state[PANEL_MAX];
static u8 ub_state[PANEL_MAX];
static u8 copr_debug_cnt;
static int support_ap_copr;

static int last_brightness_level;

#define COPR_ONE_SEC 1000000000ULL /* 1s */
struct copr_work_t {
	struct work_struct work;
	struct timer_list timer;
	struct workqueue_struct *wq;
	struct mutex mutex[PANEL_MAX];
	bool updated[PANEL_MAX];
	u8 buf[PANEL_MAX][1 + MAX_COPR_ROI * MAX_PANEL_EVENT_COPR_WRGB];
	u64 last_cmd_timestamp[PANEL_MAX];
} copr_work;
#endif


static char *panel_svc_octa_path[MAX_SVC_OCTA] = {
	"/sys/class/lcd/panel/SVC_OCTA",
	"/sys/class/lcd/panel1/SVC_OCTA2"
};

static char *ub_file_path[MAX_SVC_OCTA] = {
	"/efs/FactoryApp/ubid2",
	"/efs/FactoryApp/ubid3"
};

static char panel_ubid[MAX_SVC_OCTA][SVC_OCTA_DATA_SIZE] = {{0,},{0,}};

int get_svc_octa_index(int type) {
	switch(type) {
		case SENSOR_TYPE_PROXIMITY:
			return LCD_PANEL_SVC_OCTA1;
		case SENSOR_TYPE_SUB_PROXIMITY:
			return LCD_PANEL_SVC_OCTA2;
		default:
			return -EINVAL;
	}
}

int get_panel_lcd_type(void)
{
	char lcd_type_data[256];
	int ret;

	ret = shub_file_read(LCD_PANEL_LCD_TYPE, lcd_type_data, sizeof(lcd_type_data), 0);
	if (ret < 0) {
		shub_errf("file read error %d", ret);
		return ret;
	} else if (ret < 2){
		shub_errf("unexpected type = %s(%d)", lcd_type_data, ret);
		return ret;
	}

	if (strstr(lcd_type_data, SDC_STR))
		return SDC;
	else if (strstr(lcd_type_data, BOE_STR))
		return BOE;
	else if (strstr(lcd_type_data, CSOT_STR))
		return CSOT;
	else if (strstr(lcd_type_data, DTC_STR))
		return DTC;
	else if (strstr(lcd_type_data, Tianma_STR))
		return Tianma;
	else if (strstr(lcd_type_data, Skyworth_STR))
		return Skyworth;
	return OTHER;
}

static int fm_ready_panel(struct notifier_block *this, unsigned long event, void *ptr)
{
	shub_infof("notify event %d", (int)event);
	return NOTIFY_OK;
}

static struct notifier_block fm_notifier = {
    .notifier_call = fm_ready_panel,
};

void init_shub_panel(void)
{
	shub_infof();
	register_file_manager_ready_callback(&fm_notifier);
}

static int get_panel_ubid(int index)
{
	int ret;

	if (index >= MAX_SVC_OCTA)
		return -EINVAL;

	ret = shub_file_read(panel_svc_octa_path[index], panel_ubid[index], sizeof(panel_ubid[index]), 0);
	if (ret < 0) {
		shub_errf("file read error %d", ret);
		return ret;
	}

	return ret;
}

int save_panel_ubid(int index)
{
	int ret = 0;

	if (index >= MAX_SVC_OCTA)
		return -EINVAL;

	get_panel_ubid(index);

	ret = shub_file_write_no_wait(ub_file_path[index], panel_ubid[index], sizeof(panel_ubid[index]), 0);
	if (ret != sizeof(panel_ubid[index])) {
		shub_errf("failed");
		return -EIO;
	}

	shub_infof("ubid[%d]: %s", index, panel_ubid[index]);

	return ret;
}

bool is_panel_ubid_changed(int index)
{
	int ret = 0;
	char efs_panel_ubid[SVC_OCTA_DATA_SIZE] = {0,};

	ret = shub_file_read(ub_file_path[index], efs_panel_ubid, sizeof(efs_panel_ubid), 0);
	if (ret != sizeof(panel_ubid[index])) {
		shub_infof("there is no efs_ub_id");
		return false;
	}
	ret = get_panel_ubid(index);
	if (ret != sizeof(panel_ubid[index])) {
		shub_errf("failed read get_ub_id");
		return false;
	}
	if (strncmp(efs_panel_ubid, panel_ubid[index], SVC_OCTA_DATA_SIZE) != 0) {
		shub_errf("previous_ubid(%s)", efs_panel_ubid);
		shub_errf("current_ubid(%s)", panel_ubid[index]);
		return true;
	}

	return false;
}

#if IS_ENABLED(CONFIG_SEC_PANEL_NOTIFIER_V2) && IS_ENABLED(CONFIG_SHUB_PANEL_NOTIFY)
#define COPR_BUF_SIZE 1 + MAX_COPR_ROI * MAX_PANEL_EVENT_COPR_WRGB
static void copr_work_func(struct work_struct *work)
{
	u64 curr_timestamp = get_current_timestamp();
	int i = 0;
	int light_type;

	for (i = 0 ; i < PANEL_MAX ; i++) {
		light_type = i == 0 ? SENSOR_TYPE_LIGHT : SENSOR_TYPE_SUB_LIGHT;
		mutex_lock(&copr_work.mutex[i]);
		if (copr_work.updated[i]) {
			if (curr_timestamp - copr_work.last_cmd_timestamp[i] > COPR_ONE_SEC) {
				shub_send_command(CMD_SETVALUE, light_type, LIGHT_SUBCMD_COPR_DATA,
						(char *)&copr_work.buf[i], COPR_BUF_SIZE);
				copr_work.last_cmd_timestamp[i] = curr_timestamp;
			} else {
				shub_send_command_quitely(CMD_SETVALUE,  light_type, LIGHT_SUBCMD_COPR_DATA,
						(char *)&copr_work.buf[i], COPR_BUF_SIZE);
			}

			copr_work.updated[i] = false;
		}
		mutex_unlock(&copr_work.mutex[i]);
	}
}

static void copr_timer_func(struct timer_list *timer)
{
	if (!copr_work.wq) {
		shub_errf("copr_wq is NULL");
		return;
	}
	queue_work(copr_work.wq, &copr_work.work);
}

static int send_panel_information(int index, struct panel_event_bl_data *evdata)
{
	int buf[5] = { index, evdata->level, evdata->aor, evdata->acl_status, evdata->gradual_acl_val };
	int ret = 0;
	int light_type = index == 0 ? SENSOR_TYPE_LIGHT : SENSOR_TYPE_SUB_LIGHT;

	//TODO: send brightness + aor_ratio information to sensorhub
	ret = shub_send_command(CMD_SETVALUE, light_type,
					LIGHT_SUBCMD_PANEL_INFORMATION, (char *)&buf, sizeof(buf));

	return ret;
}

static u8 get_lcd_status(void)
{
	struct shub_data_t *shub_data = get_shub_data();
	u8 ret = 0;

	if (ub_state[0] == PANEL_EVENT_UB_CON_STATE_CONNECTED
		&& shub_data->lcd_status == LCD_ON)
		ret = LCD_ON;
	else
		ret = LCD_OFF;

	return ret;
}

static int send_ub_state(u8 index)
{
	int ret = 0;
	char enable = 0;
	int light_type = index == 0 ? SENSOR_TYPE_LIGHT : SENSOR_TYPE_SUB_LIGHT;

	if (ub_state[index] == PANEL_EVENT_UB_CON_STATE_CONNECTED)
		enable = 1;
	else if (ub_state[index] == PANEL_EVENT_UB_CON_STATE_DISCONNECTED)
		enable = 0;
	else
		return -EINVAL;

	ret = shub_send_command(CMD_SETVALUE, light_type,
					LIGHT_SUBCMD_UB_CONNECTED, &enable, sizeof(enable));

	if (index == 0 && ub_state[0] == PANEL_EVENT_UB_CON_STATE_DISCONNECTED)
		ret = shub_send_status(get_lcd_status(), NULL, 0);

	return ret;
}

static int send_copr_state(u8 index)
{
	int ret = 0;
	char enable = 0;
	char buf[2];

	copr_debug_cnt = 0;

	if (copr_state[index] == PANEL_EVENT_COPR_STATE_ENABLED)
		enable = 1;
	else if (copr_state[index] == PANEL_EVENT_COPR_STATE_DISABLED)
		enable = 0;
	else
		return -EINVAL;

	buf[0] = index;
	buf[1] = enable;

	ret = shub_send_command(CMD_SETVALUE, TYPE_HUB, COPR_STATUS, buf, sizeof(buf));

	return ret;
}

int send_screen_mode_information(u8 index, int screen_mode)
{
	int buf[2] = { index, screen_mode };
	int ret = 0;
	int light_type = index == 0 ? SENSOR_TYPE_LIGHT : SENSOR_TYPE_SUB_LIGHT;

	panel_screen_mode[index] = screen_mode;

	ret = shub_send_command(CMD_SETVALUE, light_type,
					LIGHT_SUBCMD_SCREEN_MODE_INFORMATION, (char *)&buf, sizeof(buf));

	return ret;
}

static int panel_notifier_callback(struct notifier_block *nb, unsigned long event, void *data)
{
	struct panel_notifier_event_data *evtdata = data;
	u8 index = evtdata->display_index;

	if (index >= PANEL_MAX)
	{
		shub_infof("invalid display_index=%d", index);
		return 0;
	}
	//shub_infof("event=%lu", event);

	if (event == PANEL_EVENT_BL_STATE_CHANGED) {
		struct shub_data_t *shub_data = get_shub_data();
		struct shub_sensor *sensor = get_sensor(SENSOR_TYPE_LIGHT);
		struct light_data *light_sensor_data;
		u32 brightness_resolution = shub_data->brightness_resolution;

		evtdata->d.bl.level = evtdata->d.bl.level / brightness_resolution;
		if (!sensor) {
			shub_errf("sensor is null");
			return 0;
		}

		light_sensor_data = sensor->data;
		if (light_sensor_data->ddi_support) {
			if (panel_event_bl[evtdata->display_index].level != evtdata->d.bl.level
				|| panel_event_bl[evtdata->display_index].aor != evtdata->d.bl.aor
				|| panel_event_bl[evtdata->display_index].acl_status != evtdata->d.bl.acl_status
				|| panel_event_bl[evtdata->display_index].gradual_acl_val != evtdata->d.bl.gradual_acl_val) {
				// store these values for reset
				memcpy(&panel_event_bl[index], &evtdata->d.bl, sizeof(struct panel_event_bl_data));
				shub_infof("PANEL_EVENT_BL_STATE_CHANGED, level(%d) aor(%d) acl_status(%d) acl_val(%d) resolution(%d)\n",
								evtdata->d.bl.level, evtdata->d.bl.aor, evtdata->d.bl.acl_status, evtdata->d.bl.gradual_acl_val, brightness_resolution);
				send_panel_information(index, &evtdata->d.bl);
			}
		} else {
			int i = 0;
			int cur_level = 0;
			int brightness = evtdata->d.bl.level;
			int cal_brightness = brightness / 10;
			cal_brightness *= 10;
			bool update_brightness = false;

			for (i = 0; i < light_sensor_data->brightness_array_len; i++) {
				if (brightness <= light_sensor_data->brightness_array[i]) {
					cur_level = i + 1;
					break;
				}
			}

			if (last_brightness_level != cur_level) {
				last_brightness_level = cur_level;
				update_brightness = true;
			} else if (panel_event_bl[evtdata->display_index].level != cal_brightness) {
				update_brightness = true;
			}

			if (update_brightness) {
				memcpy(&panel_event_bl[index], &evtdata->d.bl, sizeof(struct panel_event_bl_data));
				shub_infof("PANEL_EVENT_BL_STATE_CHANGED, level(%d) resolution(%d)\n",
					    evtdata->d.bl.level, brightness_resolution);
				send_panel_information(index, &evtdata->d.bl);
				panel_event_bl[evtdata->display_index].level = cal_brightness;
			}
		}
	} else if (event == PANEL_EVENT_UB_CON_STATE_CHANGED) {
		if (evtdata->state != PANEL_EVENT_UB_CON_STATE_CONNECTED
			&& evtdata->state != PANEL_EVENT_UB_CON_STATE_DISCONNECTED)	{
			shub_infof("PANEL_EVENT_UB_CON_CHANGED, event errno(%d)\n", evtdata->state);
		} else {
			ub_state[index] = evtdata->state;
			shub_infof("PANEL_EVENT_UB_CON_CHANGED, state(%d)\n", ub_state[index]);
			send_ub_state(index);
		}
	} else if (event == PANEL_EVENT_PANEL_STATE_CHANGED) {
		if (evtdata->state >= PANEL_EVENT_PANEL_STATE_OFF
			&& evtdata->state <= PANEL_EVENT_PANEL_STATE_LPM) {
			struct shub_data_t *shub_data = get_shub_data();

			if (evtdata->state == PANEL_EVENT_PANEL_STATE_OFF)
				shub_data->lcd_status = LCD_OFF;
			else if (evtdata->state == PANEL_EVENT_PANEL_STATE_ON)
				shub_data->lcd_status = LCD_ON;
			else if (evtdata->state == PANEL_EVENT_PANEL_STATE_LPM)
				shub_data->lcd_status = LCD_LPM;

			shub_infof("PANEL_EVENT_PANEL_STATE_CHANGED, event(%d) lcd_status(%d)\n",
							evtdata->state, shub_data->lcd_status);

			shub_send_status(PANEL_STATE, &shub_data->lcd_status, sizeof(shub_data->lcd_status));
			//shub_send_status(get_lcd_status());
		}
	} else if (event == PANEL_EVENT_COPR_STATE_CHANGED) {
		if (evtdata->state == PANEL_EVENT_COPR_STATE_ENABLED
			|| evtdata->state == PANEL_EVENT_COPR_STATE_DISABLED) {
			struct shub_data_t *shub_data = get_shub_data();
			copr_state[index] = evtdata->state;
			shub_infof("PANEL_EVENT_COPR_STATE_CHANGED, event(%d) lcd_status(%d)\n",
							evtdata->state, shub_data->lcd_status);
			send_copr_state(index);
		} else if (support_ap_copr && evtdata->state == PANEL_EVENT_STATE_NONE) {
			u8 buf[1 + MAX_COPR_ROI * MAX_PANEL_EVENT_COPR_WRGB] = { 0, };
			int i = 0, j = 0;

			buf[0] = index;
			for (i = 0; i < MAX_COPR_ROI; i++) {
				for (j = 0; j < MAX_PANEL_EVENT_COPR_WRGB; j++) {
					buf[1 + i * MAX_PANEL_EVENT_COPR_WRGB + j] = (u8)min(evtdata->d.copr.stat[i][j],255);
				}
			}

			mutex_lock(&copr_work.mutex[index]);
			memcpy(&copr_work.buf[index], buf, sizeof(buf));
			copr_work.updated[index] = true;
			mutex_unlock(&copr_work.mutex[index]);

			if (!timer_pending(&copr_work.timer)) {
				mod_timer(&copr_work.timer, jiffies + msecs_to_jiffies(30));
				if (get_current_timestamp() - copr_work.last_cmd_timestamp[index] > COPR_ONE_SEC) {
					queue_work(copr_work.wq, &copr_work.work);
				}
			}
		}
	} else if (event == PANEL_EVENT_SCREEN_MODE_STATE_CHANGED) {
		memcpy(&panel_event_dms[index], &evtdata->d.dms, sizeof(struct panel_event_dms_data));
		panel_screen_mode[index] = evtdata->d.screen_mode;

		shub_infof("panel screen mode %d %d", evtdata->display_index, evtdata->d.screen_mode);

		send_screen_mode_information(index, evtdata->d.screen_mode);
	}

	return 0;
}

struct notifier_block panel_notify =  {
	.notifier_call = panel_notifier_callback,
};

static void init_ap_copr(void)
{
	struct device *dev = get_shub_device();
	struct device_node *np = dev->of_node;

	if (of_property_read_u32(np, "support-ap-copr", &support_ap_copr))
		support_ap_copr = 0;
	shub_infof("support-ap-copr : %d", support_ap_copr);

	if (support_ap_copr) {
		timer_setup(&copr_work.timer, copr_timer_func, 0);
		copr_work.wq = create_singlethread_workqueue("copr_wq");
		if (!copr_work.wq)
			return;
		INIT_WORK(&copr_work.work, copr_work_func);
	}
}

void init_shub_panel_callback(void)
{
	int ret = 0;
	int i = 0;

	memset(&copr_work, 0, sizeof(struct copr_work_t));
	for (i = 0; i < PANEL_MAX; i++) {
		panel_event_bl[i].level = -1;
		copr_state[i] = PANEL_EVENT_COPR_STATE_ENABLED;
		ub_state[i] = PANEL_EVENT_UB_CON_STATE_CONNECTED;
		mutex_init(&copr_work.mutex[i]);
	}

	ret = panel_notifier_register(&panel_notify);
	if (ret < 0)
		shub_infof("panel_notifier_register failed(%d)", ret);

	init_ap_copr();
	shub_infof();
}

void remove_shub_panel_callback(void)
{
	panel_notifier_unregister(&panel_notify);
}

void disable_copr_timer(void)
{
	if (support_ap_copr) {

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 18, 0))
		timer_delete_sync(&copr_work.timer);
#else
		del_timer_sync(&copr_work.timer);
#endif
		cancel_work_sync(&copr_work.work);
	}
}

void remove_shub_panel(void)
{
	int i = 0;

	if (support_ap_copr) {
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(6, 18, 0))
		timer_delete_sync(&copr_work.timer);
#else
		del_timer_sync(&copr_work.timer);
#endif
		for (i = 0; i < PANEL_MAX; i++) {
			mutex_destroy(&copr_work.mutex[i]);
		}
		cancel_work_sync(&copr_work.work);
		destroy_workqueue(copr_work.wq);
	}

	shub_infof();
}

void sync_panel_state(void)
{
	int i = 0;

	for (i = 0; i < PANEL_MAX; i++)
	{
		if (panel_event_bl[i].level != -1)
			send_panel_information(i, &panel_event_bl[i]);

		send_ub_state(i);
		send_copr_state(i);
		send_screen_mode_information(i, panel_screen_mode[i]);
	}

}
#else
void init_shub_panel_callback(void) {}
void remove_shub_panel_callback(void) {}
void disable_copr_timer(void) {}
void remove_shub_panel(void) { shub_infof(); }
void sync_panel_state(void) {}
int send_screen_mode_information(u8 index, int screen_mode) { return 0; }
#endif
