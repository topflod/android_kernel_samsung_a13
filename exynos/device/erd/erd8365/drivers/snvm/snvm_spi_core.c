// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2024 Samsung Electronics. All rights reserved.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program;
 *
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/init.h>
#include <linux/device.h>
#include <linux/list.h>
#include <linux/irq.h>
#include <linux/jiffies.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/miscdevice.h>
#include <linux/spinlock.h>
#include <linux/spi/spi.h>
#include <linux/sched.h>
#include <linux/poll.h>
#include <linux/regulator/consumer.h>
#include <linux/ioctl.h>
#include <linux/pinctrl/consumer.h>
#ifdef CONFIG_OF
#include <linux/of_gpio.h>
#endif

#include <linux/platform_data/spi-s3c64xx.h>
#include <linux/pm_runtime.h>
#include <linux/spi/spidev.h>
#include <linux/clk.h>

#ifdef CONFIG_SPI_QCOM_GENI
#include <linux/spi/spi-geni-qcom.h>
#endif
#if IS_ENABLED(CONFIG_SPI_MSM_GENI)
struct spi_geni_qcom_ctrl_data {
	u32 spi_cs_clk_delay;
	u32 spi_inter_words_delay;
};
#endif

#include "snvm_wakelock.h"
#include "snvm_spi_core.h"

#define SPI_DEFAULT_SPEED 12000000L

/* size of maximum read/write buffer supported by driver */
#define MAX_BUFFER_SIZE   260U

/* Different driver debug lever */
enum SNVM_DEBUG_LEVEL {
	SNVM_DEBUG_OFF,
	SNVM_FULL_DEBUG
};

/* Variable to store current debug level request by ioctl */
static unsigned char debug_level = SNVM_DEBUG_OFF;

#define SNVM_DBG_MSG(msg...) do { \
		switch (debug_level) { \
		case SNVM_DEBUG_OFF: \
			break; \
		case SNVM_FULL_DEBUG: \
			pr_info("[snvm] " msg); \
			break; \
		default: \
			pr_err("[snvm] debug level %d", debug_level);\
			break; \
		}; \
	} while (0)

#define SNVM_INFO_MSG(msg...) pr_info("[snvm] " msg)

#define SNVM_ERR_MSG(msg...) pr_err("[snvm] " msg)

#define GPIO_IS_VALID(x) (gpio_is_valid(x) && x)

/* Device specific macro and structure */
struct snvm_data {
	struct mutex buffer_mutex; /* buffer mutex */
	atomic_t is_snvm_open; /* single open */
	struct spi_device *spi;  /* spi device structure */
	struct platform_device *pdev;
	struct miscdevice misc; /* char device as misc driver */

#ifdef FEATURE_SNVM_WAKELOCK
	struct snvm_wake_lock snvm_lock;
#endif
	unsigned long speed;
	int cs_gpio;

	struct regulator *snvm_pvdd;
	struct regulator *snvm_extra_pvdd;
	unsigned char *tx_buffer;
	unsigned char *rx_buffer;

	bool disable_delay;
};

static void snvm_pinctrl_config(struct snvm_data *data, bool onoff)
{
#ifdef CONFIG_SEC_SNVM_PLATFORM_DRV
	struct device *pinctrl_dev = &data->pdev->dev;
#else
	struct spi_device *spi = data->spi;
	struct device *pinctrl_dev = spi->dev.parent->parent;
#endif
	struct pinctrl *pinctrl = NULL;

	if (onoff) {
		/* ON */
		pinctrl = devm_pinctrl_get_select(pinctrl_dev, "snvm_active");
		if (IS_ERR_OR_NULL(pinctrl)) {
			SNVM_ERR_MSG("%s: skip active\n", __func__);
		} else {
			devm_pinctrl_put(pinctrl);
			SNVM_INFO_MSG("pinctrl active\n");
		}
	} else {
		/* OFF */
		pinctrl = devm_pinctrl_get_select(pinctrl_dev, "snvm_suspend");
		if (IS_ERR_OR_NULL(pinctrl)) {
			SNVM_ERR_MSG("%s: skip suspend\n", __func__);
		} else {
			devm_pinctrl_put(pinctrl);
			SNVM_INFO_MSG("pinctrl suspend\n");
		}
	}
}

static int snvm_regulator_onoff(struct snvm_data *data, int onoff)
{
	int rc = 0;
	struct regulator *snvm_pvdd = data->snvm_pvdd;
	struct regulator *snvm_extra_pvdd = data->snvm_extra_pvdd;

	if (!snvm_pvdd) {
		SNVM_ERR_MSG("%s - no regulator!\n", __func__);
		goto done;
	}

	SNVM_INFO_MSG("power %s\n", onoff ? "on":"off");
	if (onoff == 1) {
		rc = regulator_enable(snvm_pvdd);
		if (rc) {
			SNVM_ERR_MSG("%s - enable pvdd failed, rc=%d\n",
				__func__, rc);
			goto done;
		}
		if (snvm_extra_pvdd) {
			rc = regulator_enable(snvm_extra_pvdd);
			if (rc) {
				SNVM_ERR_MSG("%s - enable extra pvdd failed, rc=%d\n",
						__func__, rc);
				goto done;
			}
		}
	} else {
		rc = regulator_disable(snvm_pvdd);
		if (rc) {
			SNVM_ERR_MSG("%s - disable pvdd failed, rc=%d\n",
				__func__, rc);
			goto done;
		}
		if (snvm_extra_pvdd) {
			rc = regulator_disable(snvm_extra_pvdd);
			if (rc) {
				SNVM_ERR_MSG("%s - disable extra pvdd failed, rc=%d\n",
						__func__, rc);
				goto done;
			}
		}
	}

	if (!data->disable_delay)
		msleep(28);

	SNVM_DBG_MSG("success\n");
done:
	return rc;
}

static int snvm_open(struct inode *inode, struct file *filp)
{
	struct snvm_data *snvm_dev = container_of(filp->private_data, struct snvm_data, misc);
	int ret = 0;

	if (snvm_dev == NULL) {
		SNVM_ERR_MSG("%s: spi probe is not called\n", __func__);
		return -EAGAIN;
	}

	/* for defence MULTI-OPEN */
	if (!atomic_dec_and_test(&snvm_dev->is_snvm_open)) {
		atomic_inc(&snvm_dev->is_snvm_open);
		SNVM_ERR_MSG("%s - already opened!\n", __func__);
		ret = -EBUSY;
		goto open_err;
	}

	filp->private_data = snvm_dev;
	SNVM_INFO_MSG("open\n");

#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock(&snvm_dev->snvm_lock);
#endif

#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	snvm_pinctrl_config(snvm_dev, true);
#endif

	ret = snvm_regulator_onoff(snvm_dev, 1);
	if (ret < 0) {
		SNVM_ERR_MSG("%s : failed to turn on LDO()\n", __func__);
		goto open_err;
	}

open_err:

	return ret;
}

static int snvm_release(struct inode *inode, struct file *filp)
{
	struct snvm_data *snvm_dev = filp->private_data;
	int ret = 0;

	SNVM_INFO_MSG("close\n");

	ret = snvm_regulator_onoff(snvm_dev, 0);
	if (ret < 0)
		SNVM_ERR_MSG("test: failed to turn off LDO()\n");

#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	snvm_pinctrl_config(snvm_dev, false);
#endif

#ifdef FEATURE_SNVM_WAKELOCK
	if (wake_lock_active(&p3_dev->snvm_lock))
		wake_unlock(&snvm_dev->snvm_lock);
#endif

	SNVM_DBG_MSG("clsose Major Minor No:%d %d\n", imajor(inode), iminor(inode));

	atomic_inc(&snvm_dev->is_snvm_open);

	return ret;
}

static long snvm_ioctl(struct file *filp, unsigned int cmd,
		unsigned long arg)
{
	int ret = 0;

	switch (cmd) {
	case SNVM_SET_DBG:
		debug_level = (unsigned char)arg;
		SNVM_INFO_MSG("%s Debug level %d", __func__, debug_level);
		break;
	default:
		SNVM_ERR_MSG("%s no matching ioctl! 0x%X\n", __func__, cmd);
			ret = -EINVAL;
	}

	return ret;
}

static int snvm_spi_transfer(struct snvm_data *snvm_dev, struct spi_message *m)
{
	int ret;

	if (GPIO_IS_VALID(snvm_dev->cs_gpio)) {
		gpio_set_value(snvm_dev->cs_gpio, 0);
		udelay(23);
	}

	ret = spi_sync(snvm_dev->spi, m);

	if (GPIO_IS_VALID(snvm_dev->cs_gpio))
		gpio_set_value(snvm_dev->cs_gpio, 1);

	return ret;
}

static ssize_t snvm_write(struct file *filp, const char *buf, size_t count, loff_t *offset)
{
	int ret = -1;
	struct snvm_data *snvm_dev = filp->private_data;
	struct spi_message m;
	struct spi_transfer t;
	unsigned char *tx_buffer;
	unsigned char *rx_buffer;

	if (count > MAX_BUFFER_SIZE) {
		SNVM_ERR_MSG("%s invalid size\n", __func__);
		return -EMSGSIZE;
	}

	mutex_lock(&snvm_dev->buffer_mutex);

	tx_buffer = snvm_dev->tx_buffer;
	rx_buffer = snvm_dev->rx_buffer;

	memset(tx_buffer, 0, MAX_BUFFER_SIZE);
	memset(rx_buffer, 0, MAX_BUFFER_SIZE);

	if (copy_from_user(&tx_buffer[0], &buf[0], count)) {
		SNVM_ERR_MSG("%s : failed to copy from user space\n", __func__);
		ret = -EFAULT;
		goto write_fail;
	}

	/* Write data */
	spi_message_init(&m);
	memset(&t, 0, sizeof(t));

	t.tx_buf = tx_buffer;
	t.rx_buf = rx_buffer;
	t.len = count;

	spi_message_add_tail(&t, &m);

	ret = snvm_spi_transfer(snvm_dev, &m);
	if (ret < 0) {
		SNVM_ERR_MSG("%s error %d\n", __func__, ret);
		goto write_fail;
	} else {
		ret = count;
		SNVM_INFO_MSG("%s count %zu\n", __func__, count);
	}

write_fail:
	mutex_unlock(&snvm_dev->buffer_mutex);

	return ret;
}

static ssize_t snvm_read(struct file *filp, char *buf, size_t count, loff_t *offset)
{
	int ret = -EIO;
	struct spi_message m;
	struct spi_transfer t;
	struct snvm_data *snvm_dev = filp->private_data;
	unsigned char *tx_buffer;
	unsigned char *rx_buffer;

	if (count > MAX_BUFFER_SIZE) {
		SNVM_ERR_MSG("%s invalid size\n", __func__);
		return -EMSGSIZE;
	}

	mutex_lock(&snvm_dev->buffer_mutex);

	tx_buffer = snvm_dev->tx_buffer;
	rx_buffer = snvm_dev->rx_buffer;

	memset(tx_buffer, 0, MAX_BUFFER_SIZE);
	memset(rx_buffer, 0, MAX_BUFFER_SIZE);

	spi_message_init(&m);
	memset(&t, 0, sizeof(t));

	t.tx_buf = tx_buffer;
	t.rx_buf = rx_buffer;
	t.len = count;

	spi_message_add_tail(&t, &m);

	ret = snvm_spi_transfer(snvm_dev, &m);
	if (ret < 0) {
		SNVM_ERR_MSG("%s error %d\n", __func__, ret);
		goto read_fail;
	}

	if (copy_to_user(buf, &rx_buffer[0], count)) {
		SNVM_ERR_MSG("%s : failed to copy to user space\n", __func__);
		ret = -EFAULT;
		goto read_fail;
	}
	if (count > 1 && rx_buffer[0])
		SNVM_INFO_MSG("%s count=%zu, ret=%d\n", __func__, count, ret);
	ret = count;

read_fail:
	mutex_unlock(&snvm_dev->buffer_mutex);

	return ret;
}

/* possible fops on the p3 device */
static const struct file_operations snvm_dev_fops = {
	.owner = THIS_MODULE,
	.read = snvm_read,
	.write = snvm_write,
	.open = snvm_open,
	.release = snvm_release,
	.unlocked_ioctl = snvm_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = snvm_ioctl,
#endif
};

static void snvm_parse_dt_for_platform_device(struct device *dev, struct snvm_data *data);

static int snvm_parse_dt(struct device *dev, struct snvm_data *data)
{
#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	struct device_node *np = dev->of_node;

	data->cs_gpio = of_get_named_gpio(np, "snvm_p3,cs-gpio", 0);
	SNVM_INFO_MSG("cs-gpio : %d\n", data->cs_gpio);
#endif

	snvm_parse_dt_for_platform_device(dev, data);

	return 0;
}

static int snvm_probe(struct spi_device *spi)
{
	int ret = -1;
	struct snvm_data *data = NULL;

#if defined(CONFIG_SPI_QCOM_GENI) || IS_ENABLED(CONFIG_SPI_MSM_GENI)
	struct spi_geni_qcom_ctrl_data *delay_params = NULL;
#endif

#if (KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE)
	SNVM_INFO_MSG("%s chip select : %d , bus number = %d\n",
		__func__, spi->chip_select, spi->master->bus_num);
#else
	SNVM_INFO_MSG("%s\n", __func__);
#endif

	data = kzalloc(sizeof(*data), GFP_KERNEL);
	if (data == NULL) {
		SNVM_ERR_MSG("failed to allocate memory for module data\n");
		ret = -ENOMEM;
		goto err_exit;
	}

	ret = snvm_parse_dt(&spi->dev, data);
	if (ret) {
		SNVM_ERR_MSG("%s - Failed to parse DT\n", __func__);
		goto snvm_parse_dt_failed;
	}

	atomic_set(&data->is_snvm_open, 1);
	/* init mutex*/
	mutex_init(&data->buffer_mutex);
#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock_init(&data->snvm_lock, WAKE_LOCK_SUSPEND, "snvm_wake_lock");
#endif

#if defined(CONFIG_SPI_QCOM_GENI) || IS_ENABLED(CONFIG_SPI_MSM_GENI)
	delay_params = spi->controller_data;
	if (spi->controller_data)
		pr_err("%s ctrl data is not empty\n", __func__);
	delay_params = devm_kzalloc(&spi->dev, sizeof(struct spi_geni_qcom_ctrl_data),
			GFP_KERNEL);
	pr_info("%s success alloc ctrl_data!\n", __func__);
	delay_params->spi_cs_clk_delay = 255; /* spec: min 20us. (1/spi_clk)*255 = 21us */
	delay_params->spi_inter_words_delay = 0;
	spi->controller_data = delay_params;
#endif
	spi->bits_per_word = 8;
	spi->mode = SPI_MODE_0;
	spi->max_speed_hz = SPI_DEFAULT_SPEED;
	ret = spi_setup(spi);
	if (ret < 0) {
		SNVM_ERR_MSG("failed to do spi_setup()\n");
		goto err_misc_regi;
	}
	data->spi = spi;
	data->speed = SPI_DEFAULT_SPEED;
	data->misc.minor = MISC_DYNAMIC_MINOR;
	data->misc.name = "hestia";
	data->misc.fops = &snvm_dev_fops;
	data->misc.parent = &spi->dev;

	dev_set_drvdata(&spi->dev, data);

	ret = misc_register(&data->misc);
	if (ret < 0) {
		SNVM_ERR_MSG("misc_register failed! %d\n", ret);
		goto err_misc_regi;
	}

#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	ret = gpio_request(data->cs_gpio, "snvm_cs");
	if (ret)
		SNVM_ERR_MSG("failed to get gpio cs-gpio\n");
#endif

	snvm_pinctrl_config(data, false);

	data->tx_buffer = devm_kzalloc(&spi->dev, MAX_BUFFER_SIZE, GFP_KERNEL);
	if (data->tx_buffer == NULL) {
		SNVM_ERR_MSG("failed to allocate spi tx buf\n");
		ret = -EINVAL;
		goto err_alloc_tx_buf;
	}

	data->rx_buffer = devm_kzalloc(&spi->dev, MAX_BUFFER_SIZE, GFP_KERNEL);
	if (data->rx_buffer == NULL) {
		SNVM_ERR_MSG("failed to allocate spi rx buf\n");
		ret = -EINVAL;
		goto err_alloc_rx_buf;
	}

	SNVM_INFO_MSG("%s finished...\n", __func__);

	return ret;

err_alloc_rx_buf:
	kfree(data->tx_buffer);
err_alloc_tx_buf:
err_misc_regi:
#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock_destroy(&data->snvm_lock);
#endif
	mutex_destroy(&data->buffer_mutex);
snvm_parse_dt_failed:
	kfree(data);
err_exit:
	SNVM_ERR_MSG("ERROR: Exit : %s ret %d\n", __func__, ret);
	return ret;
}

static void snvm_remove(struct spi_device *spi)
{
	struct snvm_data *snvm_dev = dev_get_drvdata(&spi->dev);

	SNVM_DBG_MSG("Entry : %s\n", __func__);
	if (snvm_dev == NULL) {
		SNVM_ERR_MSG("%s snvm_dev is null!\n", __func__);
		return;
	}

#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock_destroy(&snvm_dev->snvm_lock);
#endif
	mutex_destroy(&snvm_dev->buffer_mutex);
	misc_deregister(&snvm_dev->misc);
	kfree(snvm_dev);
	SNVM_DBG_MSG("Exit : %s\n", __func__);
}

#ifdef CONFIG_OF
static const struct of_device_id snvm_match_table[] = {
	{ .compatible = "snvm",},
	{},
};
#else
#define snvm_match_table NULL
#endif

static struct spi_driver snvm_driver = {
	.driver = {
		.name = "snvm",
		.owner = THIS_MODULE,
#ifdef CONFIG_OF
		.of_match_table = snvm_match_table,
#endif
	},
	.probe =  snvm_probe,
	.remove = snvm_remove,
};

static int snvm_platform_dev_open(struct inode *inode, struct file *filp)
{
	struct snvm_data *snvm_dev = container_of(filp->private_data, struct snvm_data, misc);
	int ret;

	if (snvm_dev == NULL) {
		SNVM_ERR_MSG("%s: probe is not called\n", __func__);
		return -EAGAIN;
	}

	if (!atomic_dec_and_test(&snvm_dev->is_snvm_open)) {
		atomic_inc(&snvm_dev->is_snvm_open);
		SNVM_ERR_MSG("%s - already opened!\n", __func__);
		ret = -EBUSY;
		goto open_err;
	}
	SNVM_INFO_MSG("pdev open\n");

	filp->private_data = snvm_dev;
#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock(&snvm_dev->snvm_lock);
#endif

#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	snvm_pinctrl_config(snvm_dev, true);
#endif
	ret = snvm_regulator_onoff(snvm_dev, 1);
	if (ret < 0) {
		SNVM_ERR_MSG("%s : failed to turn on LDO()\n", __func__);
		goto open_err;
	}

open_err:

	return ret;
}

static int snvm_platform_dev_release(struct inode *inode, struct file *filp)
{
	struct snvm_data *snvm_dev = filp->private_data;
	int ret = 0;

	if (snvm_dev == NULL) {
		SNVM_ERR_MSG("%s: probe is not called\n", __func__);
		return -EAGAIN;
	}

	ret = snvm_regulator_onoff(snvm_dev, 0);
	if (ret < 0)
		SNVM_ERR_MSG("test: failed to turn off LDO()\n");
#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	snvm_pinctrl_config(snvm_dev, false);
#endif
#ifdef FEATURE_SNVM_WAKELOCK
	if (wake_lock_active(&snvm_dev->snvm_lock))
		wake_unlock(&snvm_dev->snvm_lock);
#endif
	SNVM_INFO_MSG("pdev close\n");

	atomic_inc(&snvm_dev->is_snvm_open);

	return ret;
}

static const struct file_operations snvm_platform_fops = {
	.owner = THIS_MODULE,
	.open = snvm_platform_dev_open,
	.release = snvm_platform_dev_release,
};

static void snvm_parse_dt_for_platform_device(struct device *dev, struct snvm_data *data)
{
	int ret = 0;
	bool force_power_disable;
	struct device_node *np = dev->of_node;

	force_power_disable = of_property_read_bool(np, "snvm-force-power-disable");
	SNVM_INFO_MSG("snvm: force disable %d\n", force_power_disable);

	data->snvm_pvdd = regulator_get(dev, "snvm-pvdd");
	if (IS_ERR(data->snvm_pvdd)) {
		SNVM_ERR_MSG("get snvm_pvdd error\n");
		data->snvm_pvdd = NULL;
	} else {
		SNVM_INFO_MSG("LDO snvm_pvdd: %pK\n", data->snvm_pvdd);

		if (force_power_disable) {
			ret = regulator_force_disable(data->snvm_pvdd);
			if (ret)
				SNVM_ERR_MSG("%s - disable snvm_pvdd, ret=%d\n",
						__func__, ret);
		}
	}

	data->snvm_extra_pvdd = regulator_get(dev, "snvm-extra-pvdd");
	if (IS_ERR(data->snvm_extra_pvdd)) {
		SNVM_ERR_MSG("snvm_extra_pvdd is not used\n");
		data->snvm_extra_pvdd = NULL;
	} else {
		SNVM_INFO_MSG("LDO snvm_extra_pvdd: %pK\n", data->snvm_extra_pvdd);

		if (force_power_disable) {
			ret = regulator_force_disable(data->snvm_extra_pvdd);
			if (ret)
				SNVM_ERR_MSG("%s - disable snvm_extra_pvdd, ret=%d\n",
						__func__, ret);
		}
	}

	data->disable_delay = of_property_read_bool(np, "snvm-disable-delay");
	SNVM_INFO_MSG("snvm disable delay: %d\n", data->disable_delay);
}

static int snvm_platform_probe(struct platform_device *pdev)
{
	struct snvm_data *data = NULL;
	int ret = -1;

	data = kzalloc(sizeof(*data), GFP_KERNEL);
	if (data == NULL) {
		SNVM_ERR_MSG("failed to allocate memory for module data\n");
		return -ENOMEM;
	}

	platform_set_drvdata(pdev, data);
	data->pdev = pdev;

	atomic_set(&data->is_snvm_open, 1);

#ifdef CONFIG_SNVM_CS_GPIO_CONTROL
	snvm_parse_dt(&pdev->dev, data);
#else
	snvm_parse_dt_for_platform_device(&pdev->dev, data);
#endif
	data->misc.minor = MISC_DYNAMIC_MINOR;
	data->misc.name = "hestia";
	data->misc.fops = &snvm_platform_fops;
	data->misc.parent = &pdev->dev;
	ret = misc_register(&data->misc);
	if (ret < 0)
		SNVM_ERR_MSG("misc_register failed! %d\n", ret);
#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock_init(&data->snvm_lock, WAKE_LOCK_SUSPEND, "snvm_wake_lock");
	SNVM_INFO_MSG("wake lock initialized\n");
#endif

	dev_set_drvdata(&pdev->dev, data);

	SNVM_INFO_MSG("%s: finished...\n", __func__);

	return 0;
}

#if (KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE)
static int snvm_platform_remove(struct platform_device *pdev)
#else
static void snvm_platform_remove(struct platform_device *pdev)
#endif
{
	struct snvm_data *snvm_data = dev_get_drvdata(&pdev->dev);

	SNVM_INFO_MSG("Entry : %s\n", __func__);
	if (snvm_data == NULL) {
		SNVM_ERR_MSG("%s snvm_data is null!\n", __func__);
		goto done;
	}

	misc_deregister(&snvm_data->misc);
#ifdef FEATURE_SNVM_WAKELOCK
	wake_lock_destroy(&snvm_data->snvm_lock);
#endif
	kfree(snvm_data);
done:
	SNVM_DBG_MSG("Exit : %s\n", __func__);
#if (KERNEL_VERSION(6, 12, 0) > LINUX_VERSION_CODE)
	return 0;
#endif
}

static const struct of_device_id snvm_secure_match_table[] = {
	{.compatible = "snvm_platform",},
	{},
};

static struct platform_driver snvm_platform_driver = {
	.driver = {
		.name = "snvm_platform",
		.owner = THIS_MODULE,
#ifdef CONFIG_OF
		.of_match_table = snvm_secure_match_table,
#endif
	},
	.probe =  snvm_platform_probe,
	.remove = snvm_platform_remove,
};

static int __init snvm_dev_init(void)
{
	int ret;
	bool use_platform_drv = false;

#ifdef CONFIG_SEC_SNVM_PLATFORM_DRV
	use_platform_drv = true;
#endif
	SNVM_INFO_MSG("Entry : %s\n", __func__);

	if (use_platform_drv) {
		ret = platform_driver_register(&snvm_platform_driver);
		SNVM_INFO_MSG("platform_driver_register %d : %s\n", ret, __func__);
	} else {
		ret = spi_register_driver(&snvm_driver);
		SNVM_INFO_MSG("snvm_driver_register %d : %s\n", ret, __func__);
	}

	return ret;
}

static void __exit snvm_dev_exit(void)
{
	bool use_platform_drv = false;

#ifdef CONFIG_SEC_SNVM_PLATFORM_DRV
	use_platform_drv = true;
#endif
	SNVM_INFO_MSG("Entry : %s\n", __func__);

	if (use_platform_drv)
		platform_driver_unregister(&snvm_platform_driver);
	else
		spi_unregister_driver(&snvm_driver);
}

module_init(snvm_dev_init);
module_exit(snvm_dev_exit);

MODULE_AUTHOR("Sec");
MODULE_DESCRIPTION("ese SPI driver");
MODULE_LICENSE("GPL");
/** @} */
