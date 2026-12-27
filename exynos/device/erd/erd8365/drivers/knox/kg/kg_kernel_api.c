/*
 * Copyright (c) 2018 Samsung Electronics Co., Ltd. All Rights Reserved
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2
 * as published by the Free Software Foundation.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/kmod.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/slab.h>
#include <linux/string.h>
#include "kg_kernel_api.h"
#include "kg_netlink.h"
#include "kg_log.h"

noinline int kgsm_send_message(const char *feature_code, size_t feature_code_size,
		const char *detail, size_t detail_size,
		int64_t value)
{
	int ret;
	size_t feature_code_len, detail_len;

	if (!kgsm_service_ready()) {
		ret = -EPERM;
		goto exit_send;
	}

	if (!kgsm_is_initialized()) {
		KG_LOG("KGSM not initialized\n");
		ret = -EACCES;
		goto exit_send;
	}

	if (!feature_code) {
		KG_LOG("Invalid feature code\n");
		ret = -EINVAL;
		goto exit_send;
	}

	feature_code_len = strnlen(feature_code, feature_code_size);
	if (feature_code_len == feature_code_size 
			|| feature_code_len > FEATURE_CODE_LENGTH) {
		KG_LOG("feature_code is not a null-terminated string %zu %zu\n",
				feature_code_len, feature_code_size);
		ret = -EINVAL;
		goto exit_send;
	}

	if (!detail) {
		detail = "";
		detail_len = 0;
	} else {
		detail_len = strnlen(detail, detail_size);
		if (detail_len == detail_size
				|| detail_len > MAX_ALLOWED_DETAIL_LENGTH) {
			KG_LOG("detail is not a null-terminated string %zu %zu\n",
					detail_len, detail_size);
			ret = -EINVAL;
			goto exit_send;
		}
	}

	ret = kgsm_send_netlink_message(feature_code, detail, value);
	if (ret == KG_NETLINK_SUCCESS) {
		KG_LOG("send netlink message success - {'%s', %zu bytes, %lld}\n",
				feature_code, detail_len, value);
	}

exit_send:
	return ret;
}
