/*
 *  sm5714b_core.c - mfd core driver for the SM5714B.
 *
 *  Copyright (C) 2019 Samsung Electronics Co.Ltd
 *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/i2c.h>
#include <linux/irq.h>
#include <linux/interrupt.h>
#include <linux/mutex.h>
#include <linux/version.h>
#include <linux/mfd/core.h>
#include <linux/mfd/sm/sm5714b/sm5714b_log.h>
#include <linux/mfd/sm/sm5714b/sm5714b.h>
#include <linux/mfd/sm/sm5714b/sm5714b-private.h>
#include <linux/regulator/machine.h>
#include <linux/usb_notify.h>
#if defined (CONFIG_OF)
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/pinctrl/consumer.h>
#endif /* CONFIG_OF */

#define SM5714B_MFD_VERSION  "YB1"

static struct mfd_cell sm5714b_devs[] = {
#if IS_ENABLED(CONFIG_MUIC_SM5714B)
	{ .name = "sm5714b-muic", },
#endif  /* CONFIG_MUIC_SM5714B */
#if IS_ENABLED(CONFIG_FUELGAUGE_SM5714B)
	{ .name = "sm5714b-fuelgauge", },
#endif  /* CONFIG_FUELGAUGE_SM5714B */
#if IS_ENABLED(CONFIG_CHARGER_SM5714B)
	{ .name = "sm5714b-charger", },
#endif  /* CONFIG_CHARGER_SM5714B */
#if IS_ENABLED(CONFIG_LEDS_SM5714B)
	{ .name = "sm5714b-fled", },
#endif /* CONFIG_LEDS_SM5714B */
};

int sm5714b_read_reg(struct i2c_client *i2c, u8 reg, u8 *dest)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_read_byte_data(i2c, reg);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
		return ret;
	}
	*dest = (ret & 0xff);

    return 0;
}
EXPORT_SYMBOL_GPL(sm5714b_read_reg);

int sm5714b_bulk_read(struct i2c_client *i2c, u8 reg, int count, u8 *buf)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

		
	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_read_i2c_block_data(i2c, reg, count, buf);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
		return ret;
	}

	return 0;
}
EXPORT_SYMBOL_GPL(sm5714b_bulk_read);

int sm5714b_read_word(struct i2c_client *i2c, u8 reg)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_read_word_data(i2c, reg);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
	}

	return ret;
}
EXPORT_SYMBOL_GPL(sm5714b_read_word);

int sm5714b_write_reg(struct i2c_client *i2c, u8 reg, u8 value)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_write_byte_data(i2c, reg, value);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
	}

	return ret;
}
EXPORT_SYMBOL_GPL(sm5714b_write_reg);

int sm5714b_bulk_write(struct i2c_client *i2c, u8 reg, int count, u8 *buf)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_write_i2c_block_data(i2c, reg, count, buf);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
		return ret;
	}

	return 0;
}
EXPORT_SYMBOL_GPL(sm5714b_bulk_write);

int sm5714b_write_word(struct i2c_client *i2c, u8 reg, u16 value)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_write_word_data(i2c, reg, value);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	mutex_unlock(&sm5714b->i2c_lock);
	if (ret < 0) {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
		return ret;
	}

	return 0;
}
EXPORT_SYMBOL_GPL(sm5714b_write_word);

int sm5714b_update_reg(struct i2c_client *i2c, u8 reg, u8 val, u8 mask)
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);
	int ret, i;
	int retry = 3;
#if defined(CONFIG_USB_HW_PARAM)
	struct otg_notify *o_notify = get_otg_notify();
#endif

	mutex_lock(&sm5714b->i2c_lock);
	for (i = 0; i < retry; i++) {
		ret = i2c_smbus_read_byte_data(i2c, reg);
		if (ret >= 0)
			break;
		sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
	}
	if (ret >= 0) {
		u8 old_val = ret & 0xff;
		u8 new_val = (val & mask) | (old_val & (~mask));
		for (i = 0; i < retry; i++) {
			ret = i2c_smbus_write_byte_data(i2c, reg, new_val);
			if (ret >= 0)
				break;
			sm5714b_info("%s:%s reg(0x%x), ret(%d)\n", MFD_DEV_NAME, __func__, reg, ret);
		}
	} else {
#if defined(CONFIG_USB_HW_PARAM)
		if (o_notify)
			inc_hw_param(o_notify, USB_CCIC_I2C_ERROR_COUNT);
#endif
	}
	mutex_unlock(&sm5714b->i2c_lock);

    return ret;
}
EXPORT_SYMBOL_GPL(sm5714b_update_reg);

#if defined(CONFIG_OF)
static int of_sm5714b_dt(struct device *dev, struct sm5714b_platform_data *pdata)
{
	struct device_node *np_sm5714b = dev->of_node;

	if (!np_sm5714b)
		return -EINVAL;

	pdata->irq_gpio = of_get_named_gpio(np_sm5714b, "sm5714b,irq-gpio", 0);
	pdata->wakeup = of_property_read_bool(np_sm5714b, "sm5714b,wakeup");

	sm5714b_info("%s: irq-gpio: %u \n", __func__, pdata->irq_gpio);

	return 0;
}
#else
static int of_sm5714b_dt(struct device *dev, struct sm5714b_platform_data *pdata)
{
	return 0;
}
#endif /* CONFIG_OF */

#if (KERNEL_VERSION(6, 3, 0) <= LINUX_VERSION_CODE)
static int sm5714b_i2c_probe(struct i2c_client *i2c)
#else
static int sm5714b_i2c_probe(struct i2c_client *i2c, const struct i2c_device_id *dev_id)
#endif
{
	struct sm5714b_dev *sm5714b;
	struct sm5714b_platform_data *pdata = i2c->dev.platform_data;

	int ret = 0;
	u8 temp = 0;

	dev_info(&i2c->dev, "%s start\n", __func__);

	sm5714b = kzalloc(sizeof(struct sm5714b_dev), GFP_KERNEL);
	if (!sm5714b) {
		dev_err(&i2c->dev, "%s: Failed to alloc mem for sm5714b\n",
								__func__);
		return -ENOMEM;
	}

	if (i2c->dev.of_node) {
		pdata = devm_kzalloc(&i2c->dev, sizeof(struct sm5714b_platform_data), GFP_KERNEL);
		if (!pdata) {
			dev_err(&i2c->dev, "Failed to allocate memory\n");
			ret = -ENOMEM;
			goto err;

		}

		ret = of_sm5714b_dt(&i2c->dev, pdata);
		if (ret < 0) {
			dev_err(&i2c->dev, "Failed to get device of_node\n");
			goto err;
		}

		i2c->dev.platform_data = pdata;
	} else {
		pdata = i2c->dev.platform_data;
	}

	sm5714b->dev = &i2c->dev;
	sm5714b->charger = i2c;
	sm5714b->irq = i2c->irq;
	sm5714b->suspended = false;
	init_waitqueue_head(&sm5714b->suspend_wait);
#if LINUX_VERSION_CODE < KERNEL_VERSION(4, 19, 188)
	wakeup_source_init(sm5714b->irq_ws, "sm5714b_mfd");   // 4.19 R
	if (!(sm5714b->irq_ws)) {
		sm5714b->irq_ws = wakeup_source_create("sm5714b_mfd"); // 4.19 Q
		if (sm5714b->irq_ws)
			wakeup_source_add(sm5714b->irq_ws);
	}
#else
	sm5714b->irq_ws = wakeup_source_register(NULL, "sm5714b_mfd"); // 5.4 R
#endif

	if (pdata) {
		sm5714b->pdata = pdata;

		pdata->irq_base = irq_alloc_descs(-1, 0, SM5714B_IRQ_NR, -1);
		if (pdata->irq_base < 0) {
			sm5714b_err("%s:%s irq_alloc_descs Fail! ret(%d)\n",
				MFD_DEV_NAME, __func__, pdata->irq_base);
			ret = -EINVAL;
			goto err;
		} else {
			sm5714b->irq_base = pdata->irq_base;
		}

		sm5714b->irq_gpio = pdata->irq_gpio;
		sm5714b->wakeup = pdata->wakeup;
	} else {
		ret = -EINVAL;
		goto err;
	}

	mutex_init(&sm5714b->i2c_lock);

	i2c_set_clientdata(i2c, sm5714b);

    /* Get Device ID & Check Charger I2C transmission */
    ret = sm5714b_read_reg(i2c, SM5714B_CHG_REG_DEVICEID, &temp);
	if (ret < 0 || (temp & 0x7) != 0x1) {
		sm5714b_err("%s:%s device not found on this channel (reg_data=0x%x)\n", MFD_DEV_NAME, __func__, temp);
		ret = -ENODEV;
		goto err_w_lock;
	}

    sm5714b->vender_id = (temp & 0x7);
    sm5714b->pmic_rev = ((temp >> 3) & 0x1F);

	// sm5714 version check.
	ret = sm5714b_read_reg(i2c, 0x4D, &temp);
	sm5714b->version = (temp & 0x03);

    sm5714b_info("%s:%s v_id=0x%x, rev=0x%x, ver = %d\n",
		MFD_DEV_NAME, __func__, sm5714b->vender_id, sm5714b->pmic_rev, sm5714b->version);
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0)
	sm5714b->fuelgauge = i2c_new_dummy(i2c->adapter, SM5714B_I2C_SADR_FG);
#else
	sm5714b->fuelgauge = i2c_new_dummy_device(i2c->adapter, SM5714B_I2C_SADR_FG);
#endif
	i2c_set_clientdata(sm5714b->fuelgauge, sm5714b);
    /* Check FG I2C transmission */
    ret = sm5714b_read_word(sm5714b->fuelgauge, SM5714B_FG_REG_DEVICE_ID);
    if ((unsigned int)ret > 0xFF) {
		sm5714b_err("%s:%s fail to setup FG I2C transmission (ret=0x%x)\n", MFD_DEV_NAME, __func__, ret);
		ret = -ENODEV;
		goto err_w_lock;
    }
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 10, 0)
	sm5714b->muic = i2c_new_dummy(i2c->adapter, SM5714B_I2C_SADR_MUIC);
#else
	sm5714b->muic = i2c_new_dummy_device(i2c->adapter, SM5714B_I2C_SADR_MUIC);
#endif
	i2c_set_clientdata(sm5714b->muic, sm5714b);
    /* Check MUIC I2C transmission */
    ret = sm5714b_read_reg(sm5714b->muic, SM5714B_MUIC_REG_DeviceID, &temp);
	if (ret < 0 || temp != 0x1) {
		sm5714b_err("%s:%s fail to setup MUIC I2C transmission (reg_data=0x%x)\n", MFD_DEV_NAME, __func__, temp);
		ret = -ENODEV;
		goto err_w_lock;
	}

	ret = sm5714b_irq_init(sm5714b);
	if (ret < 0)
		goto err_irq_init;

	ret = mfd_add_devices(sm5714b->dev, -1, sm5714b_devs, ARRAY_SIZE(sm5714b_devs), NULL, 0, NULL);
	if (ret < 0)
		goto err_mfd;

	device_init_wakeup(sm5714b->dev, pdata->wakeup);

    sm5714b_info("%s: %s done [%s]\n", MFD_DEV_NAME, __func__, SM5714B_MFD_VERSION);

	return ret;

err_mfd:
	mfd_remove_devices(sm5714b->dev);
    sm5714b_irq_exit(sm5714b);
err_irq_init:
	i2c_unregister_device(sm5714b->fuelgauge);
    i2c_unregister_device(sm5714b->muic);
err_w_lock:
	mutex_destroy(&sm5714b->i2c_lock);
err:
	kfree(sm5714b);

    return ret;
}
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 1, 0)
static int sm5714b_i2c_remove(struct i2c_client *i2c)
#else
static void sm5714b_i2c_remove(struct i2c_client *i2c)
#endif
{
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);

	mfd_remove_devices(sm5714b->dev);
    sm5714b_irq_exit(sm5714b);

	i2c_unregister_device(sm5714b->muic);
    i2c_unregister_device(sm5714b->fuelgauge);

    mutex_destroy(&sm5714b->i2c_lock);

    kfree(sm5714b);
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 1, 0)
    return 0;
#else
    return;
#endif
}

static const struct i2c_device_id sm5714b_i2c_id[] = {
	{ MFD_DEV_NAME, TYPE_SM5714B },
	{ }
};
MODULE_DEVICE_TABLE(i2c, sm5714b_i2c_id);

#if defined(CONFIG_OF)
static struct of_device_id sm5714b_i2c_dt_ids[] = {
	{ .compatible = "siliconmitus,sm5714bmfd" },
	{ },
};
MODULE_DEVICE_TABLE(of, sm5714b_i2c_dt_ids);
#endif /* CONFIG_OF */

#if defined(CONFIG_PM)
static int sm5714b_suspend(struct device *dev)
{
	struct i2c_client *i2c = container_of(dev, struct i2c_client, dev);
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);

	sm5714b->suspended =  true;

	if (device_may_wakeup(dev))
		enable_irq_wake(sm5714b->irq);

#if !defined(CONFIG_ARCH_QCOM) && !defined(CONFIG_ARCH_MEDIATEK)
	disable_irq(sm5714b->irq);
#endif

	return 0;
}

static int sm5714b_resume(struct device *dev)
{
	struct i2c_client *i2c = container_of(dev, struct i2c_client, dev);
	struct sm5714b_dev *sm5714b = i2c_get_clientdata(i2c);

#if !defined(CONFIG_SAMSUNG_PRODUCT_SHIP)
	sm5714b_info("%s:%s\n", MFD_DEV_NAME, __func__);
#endif /* CONFIG_SAMSUNG_PRODUCT_SHIP */

	sm5714b->suspended =  false;
#if defined(CONFIG_ARCH_QCOM) || defined(CONFIG_ARCH_MEDIATEK)
	wake_up(&sm5714b->suspend_wait);
#endif

	if (device_may_wakeup(dev))
		disable_irq_wake(sm5714b->irq);

#if !defined(CONFIG_ARCH_QCOM) && !defined(CONFIG_ARCH_MEDIATEK)
	enable_irq(sm5714b->irq);
#endif

	return 0;
}
#else
#define sm5714b_suspend	    NULL
#define sm5714b_resume		NULL
#endif /* CONFIG_PM */

const struct dev_pm_ops sm5714b_pm = {
	.suspend    = sm5714b_suspend,
	.resume     = sm5714b_resume,
};

static struct i2c_driver sm5714b_i2c_driver = {
	.driver		= {
		.name	= MFD_DEV_NAME,
		.owner	= THIS_MODULE,
#if defined(CONFIG_PM)
		.pm	    = &sm5714b_pm,
#endif /* CONFIG_PM */
#if defined(CONFIG_OF)
		.of_match_table	= sm5714b_i2c_dt_ids,
#endif /* CONFIG_OF */
	},
	.probe		= sm5714b_i2c_probe,
	.remove		= sm5714b_i2c_remove,
	.id_table	= sm5714b_i2c_id,
};

static int __init sm5714b_i2c_init(void)
{
	sm5714b_info("%s:%s\n", MFD_DEV_NAME, __func__);
	return i2c_add_driver(&sm5714b_i2c_driver);
}
/* init early so consumer devices can complete system boot */
subsys_initcall(sm5714b_i2c_init);

static void __exit sm5714b_i2c_exit(void)
{
	i2c_del_driver(&sm5714b_i2c_driver);
}
module_exit(sm5714b_i2c_exit);

MODULE_DESCRIPTION("SM5714B multi-function core driver");
MODULE_AUTHOR("Samsung Electronics");
MODULE_LICENSE("GPL");
MODULE_VERSION(SM5714B_MFD_VERSION);
