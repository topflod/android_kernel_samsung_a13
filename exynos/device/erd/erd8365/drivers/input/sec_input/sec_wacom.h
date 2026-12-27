/* SPDX-License-Identifier: GPL-2.0-only */
/* drivers/input/sec_input/sec_wacom.h
 *
 * Wacom specific definitions for Samsung input device driver
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#ifndef _SEC_WACOM_H_
#define _SEC_WACOM_H_

#include <linux/device.h>
#include <linux/input.h>

#if IS_ENABLED(CONFIG_SEC_ABC)
#define SEC_ABC_SEND_EVENT_TYPE_WACOM_DIGITIZER_NOT_CONNECTED "MODULE=wacom@WARN=digitizer_not_connected"
#endif

#endif /* _SEC_WACOM_H_ */
