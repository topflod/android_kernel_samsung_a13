// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * sec_pmic_abc.c
 *
 *  Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *      http://www.samsung.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 */

#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/notifier.h>
#include <linux/pmic/s2p.h>
#include <linux/string.h>
#include <linux/ctype.h>
#include <linux/sti/abc_common.h>

#define event_mask(x) (1 << x)

#define MAX_STR_LEN 64
#define MAX_IRQ_EVENT_CNT 10

struct sec_pmic_abc_info {
	struct device *dev;
	struct device_node *np;

	char warn_level[MAX_STR_LEN];
	unsigned int event_mask;
	struct notifier_block pmic_irq_nb;
};

static char *sec_pmic_abc_format_convert(const char *irq_name, char *event_irq)
{
	int len = strlen(irq_name);
	int i;

	for (i = 0; i < len; i++)
		event_irq[i] = tolower(irq_name[i]);

	return event_irq;
}

static inline bool sec_pmic_abc_check_condition(enum s2p_irq_type type, struct sec_pmic_abc_info *info)
{
	if (info->event_mask & event_mask(type))
		return true;

	return false;
}

static void sec_pmic_abc_send_event(struct s2p_irq_noti_data *irq_data, struct sec_pmic_abc_info *info)
{
	char event[MAX_STR_LEN], event_irq[MAX_STR_LEN];

	snprintf(event, sizeof(event), "MODULE=pmic@%s=%s", info->warn_level,
			sec_pmic_abc_format_convert(irq_data->name, event_irq));

	sec_abc_send_event(event);
}

static int sec_pmic_abc_event(struct notifier_block *nb,
					unsigned long unused, void *data)
{
	struct s2p_irq_noti_data *irq_data = (struct s2p_irq_noti_data *)data;
	struct sec_pmic_abc_info *info = container_of(nb, struct sec_pmic_abc_info, pmic_irq_nb);

	if (!irq_data || !irq_data->name) {
		pr_err("%s: Invalid irq data\n", __func__);
		return NOTIFY_DONE;
	}

	if (sec_pmic_abc_check_condition(irq_data->irq_type, info))
		sec_pmic_abc_send_event(irq_data, info);

	return NOTIFY_OK;
}

static int sec_pmic_abc_add_event(struct sec_pmic_abc_info *info, int size)
{
	int i;
	u32 event;

	for (i = 0; i < size; i++) {
		if (of_property_read_u32_index(info->np, "observe_event", i, &event))
			return -EINVAL;
		info->event_mask |= event_mask(event);
	}

	if (!info->event_mask)
		return -EINVAL;

	return 0;
}

static int sec_pmic_abc_register_notifier(struct notifier_block *nb)
{
	int ret = 0;

	nb->notifier_call = sec_pmic_abc_event;
	ret = s2p_register_irq_notifier(nb);

	return ret;
}

static int sec_pmic_abc_parse_dt(struct platform_device *pdev)
{
	struct sec_pmic_abc_info *info = platform_get_drvdata(pdev);
	const char *warn_level;
	int ret, event_arr_size;

	if (!info || !pdev->dev.of_node)
		return -EINVAL;

	info->np = pdev->dev.of_node;

	if (of_property_read_string(info->np, "warn_level", &warn_level)) {
		pr_err("%s: There is no warning level in device tree\n", __func__);
		return -ENOENT;
	}

	if (strncmp(warn_level, "INFO", sizeof("INFO")) && strncmp(warn_level, "WARN", sizeof("WARN"))) {
		pr_err("%s: Invalid warning level(%s), only support INFO and WARN\n", __func__, warn_level);
		return -EINVAL;
	}

	strncpy(info->warn_level, warn_level, sizeof(info->warn_level));

	if (!of_get_property(info->np, "observe_event", &event_arr_size)) {
		pr_err("%s: There is no observe event in device tree\n", __func__);
		return -ENOENT;
	}

	event_arr_size = of_property_count_u32_elems(info->np, "observe_event");

	ret = sec_pmic_abc_add_event(info, event_arr_size);
	if (ret < 0) {
		pr_err("%s: There are no valid events\n", __func__);
		return -EINVAL;
	}

	pr_info("%s: warn_level(%s), event_mask(0x%x)\n", __func__, info->warn_level, info->event_mask);

	return 0;
}

static int sec_pmic_abc_probe(struct platform_device *pdev)
{
	int ret;
	struct sec_pmic_abc_info *info;

	info = devm_kzalloc(&pdev->dev, sizeof(struct sec_pmic_abc_info), GFP_KERNEL);
	if (!info) {
		dev_err(&pdev->dev, "%s: Failed to allocate driver data\n", __func__);
		return -ENOMEM;
	}

	platform_set_drvdata(pdev, info);
	info->dev = &pdev->dev;

	ret = sec_pmic_abc_parse_dt(pdev);
	if (ret < 0) {
		dev_err(&pdev->dev, "%s: Failed to parse dt (%d)\n", __func__, ret);
		return ret;
	}

	ret = sec_pmic_abc_register_notifier(&info->pmic_irq_nb);
	if (ret < 0) {
		dev_err(&pdev->dev, "%s: Failed to register pmic notifier (%d)\n", __func__, ret);
		return ret;
	}

	return 0;
}

static const struct of_device_id sec_pmic_abc_match[] = {
	{ .compatible = "samsung,sec-pmic-abc", },
	{ },
};
MODULE_DEVICE_TABLE(of, sec_pmic_abc_match);

static struct platform_driver sec_pmic_abc_driver = {
	.driver = {
		.name = "sec-pmic-abc",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(sec_pmic_abc_match),
	},
	.probe = sec_pmic_abc_probe,
};

module_platform_driver(sec_pmic_abc_driver);

MODULE_AUTHOR("Hyunjun Lee <hyunjunk.lee@samsung.com>");
MODULE_DESCRIPTION("SEC PMIC ABC Driver");
MODULE_LICENSE("GPL");
