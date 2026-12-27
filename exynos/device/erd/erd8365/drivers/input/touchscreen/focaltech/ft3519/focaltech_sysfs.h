#ifndef _FTS_SYSFS_H_
#define _FTS_SYSFS_H_

#include <linux/device.h>

#include <linux/input/sec_input_sysfs.h>
#include <linux/input/sec_ts_sysfs.h>
int fts_get_lp_dump_show(struct device *dev, char *buf, size_t count);
int fts_fod_info_show(struct device *dev, char *buf, size_t count);
int fts_fod_pos_show(struct device *dev, char *buf, size_t count);
int fts_virtual_prox_show(struct device *dev, char *buf, size_t count);
int fts_virtual_prox_store(struct device *dev, const char *buf, size_t count, int value);
int fts_sensitivity_mode_show(struct device *dev, char *buf, size_t count);
int fts_sensitivity_mode_store(struct device *dev, const char *buf, size_t count, int value);
int fts_hw_param_show(struct device *dev, char *buf, size_t count);
struct attribute_group *fts_get_attr_group(void);
#endif //_FTS_SYSFS_H_
