/* SPDX-License-Identifier: GPL-2.0
 * Copyright (C) 2022 Samsung Electronics Co., Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef __SEC_INPUT_DUMPKEY_H__
#define __SEC_INPUT_DUMPKEY_H__




void sec_input_dumpkey_register(int dev_id, void (*callback)(struct device *dev), struct device *dev);
void sec_input_dumpkey_unregister(int dev_id);

int sec_input_dumpkey_init(void);
void sec_input_dumpkey_exit(void);
#endif /* __SEC_INPUT_DUMPKEY_H__ */
