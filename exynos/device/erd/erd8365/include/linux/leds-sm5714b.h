/*
 * sm5714.h - mfd driver for SM5714.
 *
 * Copyright (C) 2026 Samsung Electronics
 *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __LEDS_SM5714B_H__
#define __LEDS_SM5714B_H__

#define MAX_TORCH_LEVELS_5714 5

extern int32_t sm5714b_fled_mode_ctrl(int state, uint32_t brightness);
int sm5714b_fled_torch_gpio(u8 intensity);
int set_sm5714_rear_flash(const char *buf, size_t count);
int get_sm5714_rear_flash(char *buf);

#endif /* __LEDS_SM5714B_H__ */