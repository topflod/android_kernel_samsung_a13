// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2022 Samsung Electronics Co., Ltd.
 *		http://www.samsung.com
 *
 * Samsung Panel Command Control Driver.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include <linux/of_platform.h>
#include <linux/module.h>
#include <linux/seqlock.h>

#include <drm/drm_vblank.h>
#include <exynos_drm_decon.h>
#include <exynos_drm_dsim.h>
#include <exynos_drm_crtc.h>
#include <exynos_drm_connector.h>
#include <mcd_drm_dsim.h>
#include <mcd_drm_helper.h>
#ifdef CONFIG_DRM_SAMSUNG_AIQE
#include <exynos_drm_aiqe.h>
#endif
#include "panel-samsung-drv.h"
#include "mcd-panel-samsung-helper.h"
#include "../exynos_drm_dsim_sync_cmd.h"
#include "panel_drv.h"
#include <linux/sec_panel_notifier_v2.h>

#define MCD_PANEL_PROBE_DELAY_MSEC (5000)
#define MCD_PANEL_VBLANK_WAIT_TIMEOUT_MSEC (100)
#define MCD_PANEL_MODESET_POST_DELAY_MSEC (0)

static bool force_burst_cmd;
module_param(force_burst_cmd, bool, 0600);
MODULE_PARM_DESC(force_burst_cmd, "converting MIPI cmd to burst command");

#if defined(CONFIG_EXYNOS_DMA_DSIMFC)
#define MIN_SIZE_TO_DSIMFC 5
static int min_size_to_dsimfc = MIN_SIZE_TO_DSIMFC;
module_param(min_size_to_dsimfc, int, 0600);

static int force_dsimfc;
module_param(force_dsimfc, int, 0600);
MODULE_PARM_DESC(force_dsimfc, "sending MIPI cmd through DSIMFC DMA");
#endif

bool force_sync_cmd;
module_param(force_sync_cmd, bool, 0600);
MODULE_PARM_DESC(force_sync_cmd, "converting MIPI WRDISBV(51h) cmd to sync cmd");

static bool force_burst_sync_cmd;
module_param(force_burst_sync_cmd, bool, 0600);
MODULE_PARM_DESC(force_burst_sync_cmd, "converting MIPI sync cmd to burst sync command");

static int _mcd_drm_mipi_read_exec(struct mipi_dsi_device *dsi, u8 cmd, u8 *buf, int len)
{
	int ret;

	if (!dsi) {
		pr_err("%s: invalid dsi device\n", __func__);
		return -EINVAL;
	}

	if (!dsi->host) {
		dev_err(&dsi->dev, "%s: invalid dsi host\n", __func__);
		return -EINVAL;
	}

	ret = mipi_dsi_dcs_read(dsi, cmd, buf, len);
	if (ret < 0) {
		dev_err(&dsi->dev, "%s failed to write %d\n", __func__, ret);
		return ret;
	}
	if (ret != len)
		dev_warn(&dsi->dev, "%s req %d, written %d bytes\n", __func__, len, ret);

	return ret;
}

static int _mcd_drm_mipi_write_exec(struct mipi_dsi_device *dsi, const u8 *buf, int len)
{
	int ret;

	if (!dsi) {
		pr_err("%s: invalid dsi device\n", __func__);
		return -EINVAL;
	}

	if (!dsi->host) {
		dev_err(&dsi->dev, "%s: invalid dsi host\n", __func__);
		return -EINVAL;
	}

	ret = mipi_dsi_dcs_write_buffer(dsi, buf, len);
	if (ret < 0) {
		dev_err(&dsi->dev, "%s failed to write %d\n", __func__, ret);
		return ret;
	}

	/* w/a for mipi_write returned 0 when success, request fix to lsi */
	ret = len;

	if (ret != len)
		dev_warn(&dsi->dev, "%s req %d, written %d bytes\n", __func__, len, ret);

	return len;
}

int mcd_drm_mipi_write(void *_ctx, u8 cmd_id, const u8 *cmd, u32 offset, int size, u32 option)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;
	u8 gpara[4] = { 0xB0, 0x00, };
	int gpara_len = 1;
	int ret;
	struct drm_dsc_picture_parameter_set pps;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	if (!cmd) {
		panel_err(ctx, "invalid cmd data\n");
		return -ENODATA;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi->host) {
		dev_err(&dsi->dev, "%s: invalid dsi host\n", __func__);
		return -EINVAL;
	}

	if (offset) {
		if (option & DSIM_OPTION_2BYTE_GPARA)
			gpara[gpara_len++] = (offset >> 8) & 0xFF;

		gpara[gpara_len++] = offset & 0xFF;
		if (option & DSIM_OPTION_POINT_GPARA)
			gpara[gpara_len++] = cmd[0];

		ret = _mcd_drm_mipi_write_exec(dsi, gpara, gpara_len);
		if (ret < 0)
			return ret;
	}

	if (cmd_id == MIPI_DSI_WR_PPS_CMD) {
		memset(&pps, 0, sizeof(pps));
		memcpy(&pps, cmd, min((size_t)size, sizeof(pps)));
		ret = mipi_dsi_picture_parameter_set(dsi, &pps);
		if (ret == 0)
			ret = size;
	} else if (cmd_id == MIPI_DSI_WR_DSC_CMD) {
		ret = mipi_dsi_compression_mode(dsi, (*cmd) ? true : false);

		if (ret == 0)
			ret = size;
	} else {
		ret = _mcd_drm_mipi_write_exec(dsi, cmd, size);
	}

	return ret;
}

#if defined(CONFIG_EXYNOS_DMA_DSIMFC)
static inline int mcd_drm_mipi_get_spsram_constrain_align_size(u32 option)
{
	return (option & PKT_OPTION_SR_ALIGN_12) ? 12 : 16;
}

int mcd_drm_mipi_sr_write(void *_ctx, u8 cmd_id, const u8 *payload, u32 offset, int size, u32 option)
{
	return drm_mipi_fcmd_write((struct exynos_panel *)_ctx, payload, size,
			mcd_drm_mipi_get_spsram_constrain_align_size(option));
}
#endif

#define MAX_MIPI_READ_RETRY_CNT (3)
int mcd_drm_mipi_read(void *_ctx, u8 addr, u32 offset, u8 *buf, int size, u32 option)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;
	u8 gpara[4] = { 0xB0, 0x00, };
	int i, ret;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	if (!buf) {
		pr_err("%s: invalid read buffer\n", __func__);
		return -ENODATA;
	}

	dsi = to_mipi_dsi_device(ctx->dev);

	for (i = 0; i < MAX_MIPI_READ_RETRY_CNT; i++) {
		int gpara_len = 1;

		if (offset) {
			if (option & DSIM_OPTION_2BYTE_GPARA)
				gpara[gpara_len++] = (offset >> 8) & 0xFF;

			gpara[gpara_len++] = offset & 0xFF;
			if (option & DSIM_OPTION_POINT_GPARA)
				gpara[gpara_len++] = addr;

			ret = _mcd_drm_mipi_write_exec(dsi, gpara, gpara_len);
			if (ret < 0)
				return ret;
		}

		ret = _mcd_drm_mipi_read_exec(dsi, addr, buf, size);
		if (ret >= 0)
			break;
	}

	if (ret < 0)
		pr_err("failed to mipi read(ret:%d, retry:%d)\n", ret, i);

	return ret;
}

#define DSIM_TX_FLOW_CONTROL
#define MAX_DSIM_PL_SIZE (DSIM_PL_FIFO_THRESHOLD)
#define MAX_CMD_SET_SIZE (MAX_PANEL_CMD_QUEUE)

static int mipi_write_table(void *ctx, const struct cmd_set *cmd, int size, u32 option)
{
	int ret, total_size = 0;
	int i, sz_pl = 0;
#if defined(DSIM_TX_FLOW_CONTROL)
	int from = 0;
#endif
	s64 elapsed_usec;
	struct timespec64 cur_ts, last_ts, delta_ts;

	/* Todo: get flag from panel-drv */
	bool wait_tx_done = (option & DSIM_OPTION_WAIT_TX_DONE);
//	bool wait_tx_done = false;
	bool wait_vsync = false;

	if (!cmd) {
		pr_err("%s: cmd is null\n", __func__);
		return -EINVAL;
	}

	if (size <= 0) {
		pr_err("%s: invalid cmd size %d\n", __func__, size);
		return -EINVAL;
	}

	if (size > MAX_CMD_SET_SIZE) {
		pr_err("%s: exceeded MAX_CMD_SET_SIZE(%d) %d\n", __func__,
				MAX_CMD_SET_SIZE, size);
		return -EINVAL;
	}

	/* 1. Cleanup Buffer */
	exynos_drm_cmdset_cleanup(ctx);

	ktime_get_ts64(&last_ts);

	/* 2. Queue command set Buffer */
	for (i = 0; i < size; i++) {
		if (cmd[i].buf == NULL) {
			pr_err("%s: cmd[%d].buf is null\n", __func__, i);
			continue;
		}

#if defined(DSIM_TX_FLOW_CONTROL)
		/* If FIFO has no space to stack cmd, then flush first */
		if ((i - from >= (MAX_CMDSET_NUM - 1)) ||
			(sz_pl + ALIGN(cmd[i].size, 4) >= MAX_CMDSET_PAYLOAD)) {

			/* 3. Flush Command Set Buffer */
			if (exynos_drm_cmdset_flush(ctx, wait_vsync, wait_tx_done)) {
				pr_err("failed to exynos_drm_cmdset_flush\n");
				ret = -EIO;
				goto error;
			}

			pr_debug("%s: cmd_set:%d pl:%d\n", __func__, i - from, sz_pl);

			from = i;
			sz_pl = 0;
		}
#endif

		if (cmd[i].cmd_id == MIPI_DSI_WR_DSC_CMD) {
			ret = exynos_drm_cmdset_add(ctx, MIPI_DSI_COMPRESSION_MODE, cmd[i].size, cmd[i].buf);
		} else if (cmd[i].cmd_id == MIPI_DSI_WR_PPS_CMD) {
			ret = exynos_drm_cmdset_add(ctx, MIPI_DSI_PICTURE_PARAMETER_SET, cmd[i].size, cmd[i].buf);
		} else if (cmd[i].cmd_id == MIPI_DSI_WR_GEN_CMD) {
			if (cmd[i].size == 1)
				ret = exynos_drm_cmdset_add(ctx, MIPI_DSI_DCS_SHORT_WRITE, cmd[i].size, cmd[i].buf);
			else
				ret = exynos_drm_cmdset_add(ctx, MIPI_DSI_DCS_LONG_WRITE, cmd[i].size, cmd[i].buf);
		} else {
			pr_err("%s: invalid cmd_id %d\n", __func__, cmd[i].cmd_id);
			ret = -EINVAL;
			goto error;
		}

		if (ret) {
			pr_err("failed to exynos_drm_cmdset_add\n");
			goto error;
		}

		sz_pl += ALIGN(cmd[i].size, 4);
		total_size += cmd[i].size;
	}

	/* 3. Flush Command Set Buffer */
	if (exynos_drm_cmdset_flush(ctx, wait_vsync, wait_tx_done)) {
		pr_err("failed to exynos_drm_cmdset_flush\n");
		ret = -EIO;
		goto error;
	}

	ktime_get_ts64(&cur_ts);
	delta_ts = timespec64_sub(cur_ts, last_ts);
	elapsed_usec = timespec64_to_ns(&delta_ts) / 1000;
	pr_debug("%s: done (cmd_set:%d size:%d elapsed %2lld.%03lld msec)\n", __func__,
			size, total_size,
			elapsed_usec / 1000, elapsed_usec % 1000);

	ret = total_size;

error:

	return ret;
}

int mcd_drm_panel_check_probe(struct exynos_panel *ctx)
{
	int ret = 0;
	static DEFINE_MUTEX(lock);

	if (!ctx || !ctx->mcd_panel_dev)
		return -ENODEV;

	mutex_lock(&lock);
	mutex_lock(&ctx->probe_lock);
	if (ctx->mcd_panel_probed)
		goto out;

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, probe);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel probe failed(ret:%d)", ret);
		goto out;
	}
	ctx->mcd_panel_probed = true;

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, get_ddi_props, &ctx->ddi_props);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel get ddi props failed %d", ret);
		goto out;
	}

out:
	mutex_unlock(&ctx->probe_lock);
	mutex_unlock(&lock);

	return ret;
}

static int mcd_drm_panel_display_on(struct exynos_panel *ctx)
{
	if (!ctx)
		return -ENODEV;

	queue_delayed_work(ctx->wqs[MCD_DRM_DRV_WQ_FIRST_FRAME].wq,
			&ctx->wqs[MCD_DRM_DRV_WQ_FIRST_FRAME].dwork, msecs_to_jiffies(0));
	panel_info(ctx, "MCD_DRM_DRV_WQ_FIRST_FRAME queued\n");

	queue_delayed_work(ctx->wqs[MCD_DRM_DRV_WQ_DISPON].wq,
			&ctx->wqs[MCD_DRM_DRV_WQ_DISPON].dwork, msecs_to_jiffies(0));
	panel_info(ctx, "MCD_DRM_DRV_WQ_DISPON queued\n");

	return 0;
}

int mcd_drm_mipi_get_state(void *_ctx)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi->host) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);

	return (dsim->state == DSIM_STATE_SUSPEND) ?
		CTRL_INTERFACE_STATE_INACTIVE : CTRL_INTERFACE_STATE_ACTIVE;
}

static int mcd_drm_panel_set_display_mode(struct exynos_panel *ctx,
		const struct exynos_panel_mode *pmode)
{
	const struct drm_display_mode *mode;
	struct panel_display_mode *pdm;
	int ret;

	if (!ctx || !pmode)
		return -EINVAL;

	mode = &pmode->mode;

	panel_debug(ctx, "+\n");

	pdm = mcd_drm_panel_epm_to_pdm(ctx, pmode);
	if (pdm == NULL) {
		panel_err(ctx, "%dx%d@%d is not found",
				mode->hdisplay, mode->vdisplay,
				drm_mode_vrefresh(mode));
		return -EINVAL;
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, set_display_mode, pdm);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel set_display_mode failed %d", ret);
		return ret;
	}

	queue_delayed_work(ctx->wqs[MCD_DRM_DRV_WQ_MODESET_POST].wq,
			&ctx->wqs[MCD_DRM_DRV_WQ_MODESET_POST].dwork,
			msecs_to_jiffies(MCD_PANEL_MODESET_POST_DELAY_MSEC));

	panel_info(ctx, "drm-mode:%s, panel-mode:%s\n",
			mode->name, pdm->name);

	panel_debug(ctx, "-\n");

	return 0;
}

static int parse_hdr_info(struct device_node *node, struct panel_hdr_info *hdr)
{
	int ret;
	u32 formats = 0;

	if (!node) {
		pr_err("%s node is null\n", __func__);
		return -EINVAL;
	}

	if (!hdr) {
		pr_err("%s hdr is null\n", __func__);
		return -EINVAL;
	}

	ret = of_property_read_u32(node, "SLSI,hdr_formats", &formats);
	if (ret) {
		pr_err("%s: can't get hdr format(%d)\n", __func__, ret);
		return -EINVAL;
	}

	hdr->formats = formats;
	of_property_read_u32(node, "SLSI,hdr_max_luma", &hdr->max_luma);
	of_property_read_u32(node, "SLSI,hdr_max_avg_luma", &hdr->max_avg_luma);
	of_property_read_u32(node, "SLSI,hdr_min_luma", &hdr->min_luma);

	pr_info("support hdr info: formats: %x, luma max: %d, avg: %d, min:%d\n",
		formats, hdr->max_luma, hdr->max_avg_luma, hdr->min_luma);

	return 0;
}

static int parse_panel_info(struct exynos_panel *ctx, struct device_node *np)
{
	int ret;
	struct panel_device *panel;

	if (!ctx) {
		pr_err("%s ctx is null\n", __func__);
		return -EINVAL;
	}

	panel = ctx->mcd_panel_dev;
	if (!panel) {
		panel_err(ctx, "panel is null\n");
		return -EINVAL;
	}

	ret = parse_hdr_info(np, &panel->hdr);
	if (ret)
		panel_err(ctx, "failed to parse hdr info\n");

	return 0;
}

int mcd_drm_parse_dt(void *_ctx, struct device_node *np)
{
	int ret;
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);

	if (!np) {
		panel_err(ctx, "dt ptr is NULL\n");
		return -EINVAL;
	}

	panel_info(ctx, "+\n");

	ret = parse_panel_info(ctx, np);
	if (ret)
		panel_err(ctx, "failed to parse panel info\n");

	panel_info(ctx, "-\n");

	return 0;
}
#ifdef CONFIG_DRM_SAMSUNG_AIQE
static struct exynos_aiqe *panel_adapter_get_aiqe(struct exynos_panel *ctx)
{
	struct drm_device *drm_dev;
	struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc = NULL;
	enum exynos_drm_output_type output_type = (ctx->id == 1) ?
		EXYNOS_DISPLAY_TYPE_DSI1 : EXYNOS_DISPLAY_TYPE_DSI;

	drm_dev = ctx->exynos_connector.base.dev;
	if (!drm_dev) {
		panel_info(ctx, "drm_dev has null\n");
		return NULL;
	}

	drm_for_each_crtc(crtc, drm_dev)
		if (to_exynos_crtc(crtc)->possible_type & output_type) {
			exynos_crtc = to_exynos_crtc(crtc);
			break;
		}

	if (!exynos_crtc) {
		panel_info(ctx, "exynos_crtc has null\n");
		return NULL;
	}

	return exynos_crtc->aiqe;
}

static ssize_t snprintf_aiqe_copr_stat(char *buf, size_t size,
		struct aiqe_reg_copr_stat *copr_stat)
{
	int i, len = 0;

	for (i = 0; i < ARRAY_SIZE(copr_stat->stat); i++) {
		len += snprintf(buf + len, size - len,
				"%02X%02X%02X%02X%s",
				copr_stat->stat[i][AIQE_COPR_WRGB_W],
				copr_stat->stat[i][AIQE_COPR_WRGB_R],
				copr_stat->stat[i][AIQE_COPR_WRGB_G],
				copr_stat->stat[i][AIQE_COPR_WRGB_B],
				(i + 1 < ARRAY_SIZE(copr_stat->stat)) ? " " : "\n");
	}

	return len;
}

static inline void panel_adapter_send_copr_stat_notify(
		struct exynos_panel *ctx, struct aiqe_reg_copr_stat *copr_stat)
{
	struct panel_notifier_event_data evt_data = {
		.display_index = 0,
		.state = PANEL_EVENT_STATE_NONE,
	};
	unsigned long seq;
	int retry = 0;
	char buf[128];

	if (!ctx) {
		pr_err("%s: invalid ctx\n", __func__);
		return;
	}

	evt_data.display_index = ctx->id;

	do {
		if (++retry > MAX_COPR_STAT_RETRIES) {
			panel_err(ctx, "failed to copy copr_stat(retry:%d)\n", retry);
			break;
		}

		seq = read_seqcount_begin(&copr_stat->seq);
		memcpy(evt_data.d.copr.stat, copr_stat->stat, sizeof(copr_stat->stat));
		evt_data.d.copr.nr_stat = ARRAY_SIZE(copr_stat->stat);
	} while (read_seqcount_retry(&copr_stat->seq, seq));

	panel_notifier_call_chain(PANEL_EVENT_COPR_STATE_CHANGED, &evt_data);

	snprintf_aiqe_copr_stat(buf, PAGE_SIZE, copr_stat);
	panel_debug(ctx, "notify PANEL_EVENT_COPR_STATE_CHANGED(stat:%s)\n", buf);
}

static int panel_adapter_copr_thread(void *data)
{
	struct exynos_panel *ctx = data;
	struct panel_adapter_thread *t =
		&ctx->threads[PANEL_ADAPTER_COPR_THREAD];
	struct exynos_aiqe *aiqe;
	bool should_stop = false;
	int ret;

	aiqe = panel_adapter_get_aiqe(ctx);
	if (!aiqe)
		return -EINVAL;

	panel_debug(ctx, "start\n");

	while (!kthread_should_stop()) {
		ret = wait_event_interruptible(aiqe->copr_wait,
				(should_stop = t->should_stop) || kthread_should_stop() ||
				(atomic_read(&aiqe->copr_update_cnt) > 0));

		if (should_stop)
			break;

		if (!ret) {
			panel_adapter_send_copr_stat_notify(ctx, &aiqe->copr_stat);
			atomic_dec(&aiqe->copr_update_cnt);
		}
	}

	panel_debug(ctx, "end\n");

	return 0;
}
#endif

void wq_vblank_handler(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w;
	struct exynos_panel *ctx;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct drm_crtc *crtc;
	int ret;

	if (!data) {
		pr_err("%s: invalid work_struct\n", __func__);
		return;
	}

	w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	ctx = wq_to_exynos_panel(w);

	panel_debug(ctx, "+\n");
	down_read(&ctx->panel_drm_state_lock);
	if (ctx->panel_drm_state != PANEL_DRM_STATE_ENABLED) {
		panel_err(ctx, "panel drm state is invalid\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi->host) {
		panel_err(ctx, "invalid dsi\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	crtc = dsim->encoder->base.crtc;
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	ret = mcd_drm_crtc_wait_one_vblank_timeout(crtc, MCD_PANEL_VBLANK_WAIT_TIMEOUT_MSEC * 1000);
	if (!ret)
		panel_warn(ctx, "vblank timed out.\n");


	atomic_inc(&w->count);
	wake_up_interruptible_all(&w->wait);

dec_exit:
	up_read(&ctx->panel_drm_state_lock);
	w->ret = ret;
	panel_debug(ctx, "- %d\n", w->ret);
}

void wq_framedone_handler(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w;
	struct exynos_panel *ctx;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc;
	struct drm_crtc_state *crtc_state;
	int ret = 0;
	struct decon_device *decon;
	int fps;
	u32 framestart_timeout;

	if (!data) {
		pr_err("%s: invalid work_struct\n", __func__);
		return;
	}

	w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	ctx = wq_to_exynos_panel(w);

	panel_debug(ctx, "+\n");
	down_read(&ctx->panel_drm_state_lock);
	if (unlikely(ctx->panel_drm_state != PANEL_DRM_STATE_ENABLED)) {
		panel_err(ctx, "panel drm state is not enabled\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi->host) {
		panel_err(ctx, "invalid dsi host\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	crtc = dsim->encoder->base.crtc;
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		ret = -EINVAL;
		goto dec_exit;
	}
	exynos_crtc = to_exynos_crtc(crtc);
	crtc_state = crtc->state;

	/* The following code prevents garbage screen in the first frame
	 * when it is turned on in the connected state
	 * after the panel is turned off without connection.
	 */
	if (crtc_state->no_vblank)
		usleep_range(100000, 100100);

	decon = exynos_crtc->ctx;
	if (!decon) {
		panel_err(ctx, "invalid decon\n");
		ret = -EINVAL;
		goto dec_exit;
	}

	fps = decon->config.fps ?: 60;
	framestart_timeout = MSEC_PER_SEC * 5 / fps;

	if (!wait_for_completion_timeout(&decon->framestart_done,
		msecs_to_jiffies(framestart_timeout))) {
		panel_err(ctx, "framestart timeout\n");
	}

	atomic_inc(&w->count);

dec_exit:
	up_read(&ctx->panel_drm_state_lock);
	w->ret = ret;
	panel_debug(ctx, "- %d\n", w->ret);
}

void wq_framedone_handler_fsync(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);

	wq_framedone_handler(data);
	wake_up_interruptible_all(&w->wait);
}

void wq_framedone_handler_dispon(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	struct exynos_panel *ctx = container_of(w, struct exynos_panel, wqs[MCD_DRM_DRV_WQ_DISPON]);
	int ret;

	panel_info(ctx, "+\n");

	if (!ctx->ddi_props.support_avoid_sandstorm)
		wq_framedone_handler(data);

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, display_on);
	if (ret < 0)
		panel_err(ctx, "failed to display_on(ret:%d)\n", ret);

	panel_info(ctx, "-\n");
}

void mcd_panel_probe_handler(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	struct exynos_panel *ctx = container_of(w, struct exynos_panel, wqs[MCD_DRM_DRV_WQ_PANEL_PROBE]);
	int ret;

	panel_info(ctx, "+\n");

	ret = mcd_drm_panel_check_probe(ctx);
	if (ret < 0)
		panel_err(ctx, "mcd-panel not probed(ret:%d)\n", ret);

	panel_info(ctx, "-\n");
}

void wq_framedone_handler_first_frame(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	struct exynos_panel *ctx = container_of(w, struct exynos_panel, wqs[MCD_DRM_DRV_WQ_FIRST_FRAME]);
	int ret;

	wq_framedone_handler(data);

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, first_frame);
	if (ret < 0)
		panel_err(ctx, "failed to first frame(ret:%d)", ret);
}

__visible_for_testing int mcd_drm_wait_work(void *_ctx, u32 work_idx, u32 timeout)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mcd_drm_drv_wq *w;
	unsigned int count;
	int ret;

	if (!ctx) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	if (work_idx >= MAX_MCD_DRM_DRV_WQ) {
		panel_err(ctx, "invalid range %d\n", work_idx);
		return -EINVAL;
	}

	if (!timeout) {
		panel_err(ctx, "timeout must be greater than 0\n");
		return -EINVAL;
	}

	w = &ctx->wqs[work_idx];
	if (!w->wq) {
		panel_err(ctx, "invalid workqueue\n");
		return -EFAULT;
	}

	count = atomic_read(&w->count);
	panel_debug(ctx, "+ count: %u\n", count);
	if (!queue_delayed_work(w->wq, &w->dwork, msecs_to_jiffies(0))) {
		panel_err(ctx, "failed to queueing work\n");
		return -EINVAL;
	}

	ret = wait_event_interruptible_timeout(w->wait,
		count < atomic_read(&w->count), msecs_to_jiffies(timeout));
	panel_debug(ctx, "- ret %d\n", ret);
	if (ret == 0) {
		panel_warn(ctx, "timeout %d, %dms\n", ret, timeout);
		return -ETIMEDOUT;
	}
	panel_debug(ctx, "- count: %u\n", atomic_read(&w->count));

	return 0;
}

__visible_for_testing inline int mcd_drm_wait_for_vsync(void *ctx, u32 timeout)
{
	return mcd_drm_wait_work(ctx, MCD_DRM_DRV_WQ_VSYNC, timeout);
}

__visible_for_testing inline int mcd_drm_wait_for_fsync(void *ctx, u32 timeout)
{
	return mcd_drm_wait_work(ctx, MCD_DRM_DRV_WQ_FSYNC, timeout);
}

struct exynos_drm_crtc *exynos_panel_to_exynos_drm_crtc(struct exynos_panel *_ctx)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	const struct drm_crtc *crtc;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return NULL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	dsim = host_to_dsi(dsi->host);
	crtc = dsim_get_crtc(dsim);
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		return NULL;
	}

	return to_exynos_crtc(crtc);
}

__visible_for_testing int mcd_panel_set_bypass(void *_ctx, bool on)
{
	struct exynos_drm_crtc *exynos_crtc = exynos_panel_to_exynos_drm_crtc(_ctx);

	if (!exynos_crtc)
		return -EINVAL;

	return mcd_drm_set_bypass(exynos_crtc, on);
}

__visible_for_testing int mcd_panel_set_commit_retry(void *_ctx, bool on)
{
	struct exynos_drm_crtc *exynos_crtc = exynos_panel_to_exynos_drm_crtc(_ctx);

	if (!exynos_crtc)
		return -EINVAL;

	return mcd_drm_set_commit_retry(exynos_crtc, on);
}

__visible_for_testing int mcd_panel_get_bypass(void *_ctx)
{
	struct exynos_drm_crtc *exynos_crtc = exynos_panel_to_exynos_drm_crtc(_ctx);

	if (!exynos_crtc)
		return -EINVAL;

	return mcd_drm_get_bypass(exynos_crtc);
}

__visible_for_testing int mcd_drm_set_lpdt(void *_ctx, bool on)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	if (!dsim) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	panel_info(ctx, "%s\n", on ? "on" : "off");

	if (on)
		dsi->mode_flags |= MIPI_DSI_MODE_LPM;
	else
		dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	return 0;
}

__visible_for_testing int mcd_drm_dpu_register_dump(void *_ctx)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	const struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc;
	const struct exynos_drm_crtc_ops *crtc_ops;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	if (!dsim) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	crtc = dsim->encoder->base.crtc;
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		return -EINVAL;
	}

	exynos_crtc = to_exynos_crtc(crtc);
	crtc_ops = exynos_crtc->ops;
	if (!crtc_ops) {
		panel_err(ctx, "invalid crtc_ops\n");
		return -EINVAL;
	}

	if (!crtc_ops->dump_register) {
		panel_err(ctx, "dump_register is null\n");
		return -EINVAL;
	}

	crtc_ops->dump_register(exynos_crtc);

	return 0;
}

__visible_for_testing int mcd_drm_dpu_event_log_print(void *_ctx)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	const struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc;
	const struct exynos_drm_crtc_ops *crtc_ops;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	if (!dsim) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	crtc = dsim->encoder->base.crtc;
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		return -EINVAL;
	}

	exynos_crtc = to_exynos_crtc(crtc);
	crtc_ops = exynos_crtc->ops;
	if (!crtc_ops) {
		panel_err(ctx, "invalid crtc_ops\n");
		return -EINVAL;
	}
	if (!crtc_ops->dump_event_log) {
		panel_err(ctx, "dump_event_log is null\n");
		return -EINVAL;
	}

	crtc_ops->dump_event_log(exynos_crtc);

	return 0;
}

__visible_for_testing int mcd_drm_emergency_off(void *_ctx)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	const struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc;
	const struct exynos_drm_crtc_ops *crtc_ops;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	if (!dsim) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	crtc = dsim->encoder->base.crtc;
	if (!crtc) {
		panel_err(ctx, "invalid crtc\n");
		return -EINVAL;
	}

	exynos_crtc = to_exynos_crtc(crtc);
	crtc_ops = exynos_crtc->ops;
	if (!crtc_ops) {
		panel_err(ctx, "invalid crtc_ops\n");
		return -EINVAL;
	}

	if (!crtc_ops->emergency_off) {
		panel_err(ctx, "emergency_off is null\n");
		return -ENOENT;
	}
	crtc_ops->emergency_off(exynos_crtc);

	return 0;
}

__visible_for_testing int mcd_drm_trigger_recovery(void *_ctx)
{
	struct exynos_panel *ctx = (struct exynos_panel *)_ctx;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	const struct drm_crtc *crtc;
	struct exynos_drm_crtc *exynos_crtc;
	struct decon_device *decon;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	dsim = host_to_dsi(dsi->host);
	crtc = dsim_get_crtc(dsim);
	if (!crtc) {
		panel_err(ctx, "crtc is null\n");
		return -EINVAL;
	}

	exynos_crtc = to_exynos_crtc(crtc);
	decon = exynos_crtc->ctx;
	if (!decon) {
		panel_err(ctx, "invalid decon\n");
		return -ENODEV;
	}

	if (!mcd_drm_decon_is_recovery_supported(decon)) {
		panel_err(ctx, "recovery not supported\n");
		return -ENOENT;
	}

	if (mcd_drm_decon_is_recovery_begin(decon)) {
		panel_info(ctx, "is skipped(recovery started)\n");
		return -EBUSY;
	}

	decon_trigger_recovery(exynos_crtc, "mcd_uevent");
	if (mcd_drm_set_bypass(exynos_crtc, true))
		panel_err(ctx, "failed to set bypass\n");

	return 0;
}

__visible_for_testing int mcd_drm_skip_flush(void *_ctx)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = _ctx;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);

	dsim_set_packetgo_ready_pending(dsim, true, true);

	panel_debug(ctx, "dsim_set_packetgo_ready_pending: true \n");

	return 0;
}

#if IS_ENABLED(CONFIG_PANEL_FREQ_HOP) || \
	IS_ENABLED(CONFIG_USDM_PANEL_FREQ_HOP) || \
	IS_ENABLED(CONFIG_USDM_SDP_ADAPTIVE_MIPI) || \
	IS_ENABLED(CONFIG_USDM_ADAPTIVE_MIPI)
static int mcd_drm_panel_set_osc(struct exynos_panel *ctx, u32 frequency)
{
	struct panel_clock_info info;
	int ret;

	if (!ctx) {
		pr_err("%s: invalid param\n", __func__);
		return -EINVAL;
	}

	info.clock_id = CLOCK_ID_OSC;
	info.clock_rate = frequency;

	ret = call_mcd_panel_func(ctx->mcd_panel_dev,
			req_set_clock, &info);
	if (ret < 0) {
		panel_err(ctx, "failed to set osc\n");
		return ret;
	}

	return 0;
}

static int mcd_drm_panel_set_ffc(struct exynos_panel *ctx, u32 frequency)
{
	struct panel_clock_info info;
	int ret;

	if (!ctx) {
		pr_err("%s: invalid param\n", __func__);
		return -EINVAL;
	}

	info.clock_id = CLOCK_ID_DSI;
	info.clock_rate = frequency;

	ret = call_mcd_panel_func(ctx->mcd_panel_dev,
			req_set_clock, &info);
	if (ret < 0) {
		panel_err(ctx, "failed to set ffc\n");
		return ret;
	}

	return 0;
}

__visible_for_testing int mcd_drm_set_freq_hop(void *_ctx,
		struct freq_hop_param *param)
{
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct exynos_panel *ctx = _ctx;
	int ret;

	if (!ctx || !ctx->dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = container_of(dsi->host, struct dsim_device, dsi_host);
	ret = mcd_dsim_update_dsi_freq(dsim, param->dsi_freq);
	if (ret < 0) {
		panel_err(ctx, "failed to update dsi_freq(%d)\n", param->dsi_freq);
		return ret;
	}

	ret = mcd_drm_panel_set_ffc(ctx, param->dsi_freq);
	if (ret < 0) {
		panel_err(ctx, "failed to set ffc(%d)\n", param->dsi_freq);
		return ret;
	}

	ret = mcd_drm_panel_set_osc(ctx, param->osc_freq);
	if (ret < 0) {
		panel_err(ctx, "failed to set osc(%d)\n", param->osc_freq);
		return ret;
	}

	return 0;
}
#endif

struct panel_adapter_funcs mcd_panel_adapter_funcs = {
	.read = mcd_drm_mipi_read,
	.write = mcd_drm_mipi_write,
#if defined(CONFIG_EXYNOS_DMA_DSIMFC)
	.sr_write = mcd_drm_mipi_sr_write,
#else
	.sr_write = NULL,
#endif
	.write_table = mipi_write_table,
	.get_state = mcd_drm_mipi_get_state,
	.parse_dt = mcd_drm_parse_dt,
	.wait_for_vsync = mcd_drm_wait_for_vsync,
	.wait_for_fsync = mcd_drm_wait_for_fsync,
	.set_bypass = mcd_panel_set_bypass,
	.get_bypass = mcd_panel_get_bypass,
	.set_lpdt = mcd_drm_set_lpdt,
	.dpu_register_dump = mcd_drm_dpu_register_dump,
	.dpu_event_log_print = mcd_drm_dpu_event_log_print,
	.set_commit_retry = mcd_panel_set_commit_retry,
	.emergency_off = mcd_drm_emergency_off,
#if IS_ENABLED(CONFIG_PANEL_FREQ_HOP) || \
	IS_ENABLED(CONFIG_USDM_PANEL_FREQ_HOP) || \
	IS_ENABLED(CONFIG_USDM_SDP_ADAPTIVE_MIPI) || \
	IS_ENABLED(CONFIG_USDM_ADAPTIVE_MIPI)
	.set_freq_hop = mcd_drm_set_freq_hop,
#endif
	.trigger_recovery = mcd_drm_trigger_recovery,
	.skip_flush = mcd_drm_skip_flush,
};

static char *panel_adapter_thread_names[MAX_PANEL_ADAPTER_THREAD] = {
	[PANEL_ADAPTER_COPR_THREAD] = "panel-adapter-copr",
};

static panel_adapter_thread_fn panel_adapter_thread_fns[MAX_PANEL_ADAPTER_THREAD] = {
#ifdef CONFIG_DRM_SAMSUNG_AIQE
	[PANEL_ADAPTER_COPR_THREAD] = panel_adapter_copr_thread,
#endif
};

static int panel_adapter_create_thread(struct exynos_panel *ctx)
{
	size_t i;

	if (unlikely(!ctx)) {
		panel_warn(ctx, "ctx is null\n");
		return 0;
	}

	for (i = 0; i < ARRAY_SIZE(ctx->threads); i++) {
		if (panel_adapter_thread_fns[i] == NULL)
			continue;

		panel_info(ctx, "%s:init\n",
				panel_adapter_thread_names[i]);
		ctx->threads[i].should_stop = false;
		init_waitqueue_head(&ctx->threads[i].wait);
		ctx->threads[i].thread =
			kthread_run(panel_adapter_thread_fns[i], ctx,
					"%s", panel_adapter_thread_names[i]);
		if (IS_ERR_OR_NULL(ctx->threads[i].thread)) {
			panel_err(ctx, "failed to run %s thread\n",
					panel_adapter_thread_names[i]);
			ctx->threads[i].thread = NULL;
			return PTR_ERR(ctx->threads[i].thread);
		}
		panel_info(ctx, "%s:done\n",
				panel_adapter_thread_names[i]);
	}

	return 0;
}

static int panel_adapter_destroy_thread(struct exynos_panel *ctx)
{
	size_t i;

	if (unlikely(!ctx)) {
		panel_warn(ctx, "ctx is null\n");
		return 0;
	}

	for (i = 0; i < ARRAY_SIZE(ctx->threads); i++) {
		if (panel_adapter_thread_fns[i] == NULL)
			continue;

		if (IS_ERR_OR_NULL(ctx->threads[i].thread))
			continue;

		ctx->threads[i].should_stop = true;
		/* wake up waitqueue to stop */
		wake_up_interruptible_all(&ctx->threads[i].wait);
		/* kthread_should_stop() == true */
		kthread_stop(ctx->threads[i].thread);
	}

	return 0;
}

void wq_modeset_post_handler(struct work_struct *data)
{
	struct mcd_drm_drv_wq *w = container_of(to_delayed_work(data), struct mcd_drm_drv_wq, dwork);
	struct exynos_panel *ctx = container_of(w, struct exynos_panel, wqs[MCD_DRM_DRV_WQ_MODESET_POST]);
	struct panel_display_mode *pdm;
	int ret;

	pdm = mcd_drm_panel_epm_to_pdm(ctx, ctx->current_mode);
	if (pdm == NULL)
		panel_warn(ctx, "failed to find pmode\n");

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, set_display_mode_post, pdm);
	if (ret < 0 && ret != -ENOENT)
		panel_err(ctx, "failed to execute set_display_mode_post (ret:%d)\n", ret);
}

work_func_t mcd_drm_drv_wq_fns[MAX_MCD_DRM_DRV_WQ] = {
	[MCD_DRM_DRV_WQ_VSYNC] = wq_vblank_handler,
	[MCD_DRM_DRV_WQ_FSYNC] = wq_framedone_handler_fsync,
	[MCD_DRM_DRV_WQ_DISPON] = wq_framedone_handler_dispon,
	[MCD_DRM_DRV_WQ_PANEL_PROBE] = mcd_panel_probe_handler,
	[MCD_DRM_DRV_WQ_FIRST_FRAME] = wq_framedone_handler_first_frame,
	[MCD_DRM_DRV_WQ_MODESET_POST] = wq_modeset_post_handler,
};

char *mcd_drm_drv_wq_names[MAX_MCD_DRM_DRV_WQ] = {
	[MCD_DRM_DRV_WQ_VSYNC] = "wq_vsync",
	[MCD_DRM_DRV_WQ_FSYNC] = "wq_fsync",
	[MCD_DRM_DRV_WQ_DISPON] = "wq_dispon",
	[MCD_DRM_DRV_WQ_PANEL_PROBE] = "wq_panel_probe",
	[MCD_DRM_DRV_WQ_FIRST_FRAME] = "wq_first_frame",
	[MCD_DRM_DRV_WQ_MODESET_POST] = "wq_modeset_post",
};

int mcd_drm_drv_wq_exit(struct exynos_panel *ctx)
{
	struct mcd_drm_drv_wq *w;
	int i;

	if (!ctx) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	for (i = 0; i < MAX_MCD_DRM_DRV_WQ; i++) {
		if (!mcd_drm_drv_wq_fns[i])
			continue;

		w = &ctx->wqs[i];
		if (w->wq) {
			destroy_workqueue(w->wq);
			w->wq = NULL;
		}
	}
	return 0;
}

int mcd_drm_drv_wq_init(struct exynos_panel *ctx)
{
	struct mcd_drm_drv_wq *w;
	int ret, i;

	if (!ctx) {
		pr_err("%s: invalid ctx\n", __func__);
		return -EINVAL;
	}

	for (i = 0; i < MAX_MCD_DRM_DRV_WQ; i++) {
		if (!mcd_drm_drv_wq_fns[i])
			continue;

		w = &ctx->wqs[i];
		w->index = i;
		INIT_DELAYED_WORK(&w->dwork, mcd_drm_drv_wq_fns[i]);
		w->wq = create_singlethread_workqueue(mcd_drm_drv_wq_names[i]);
		if (!w->wq) {
			panel_err(ctx, "failed to workqueue initialize %s\n", mcd_drm_drv_wq_names[i]);
			ret = mcd_drm_drv_wq_exit(ctx);
			if (ret < 0)
				panel_err(ctx, "failed to wq_exit %d\n", ret);
			return -EINVAL;
		}
		w->name = mcd_drm_drv_wq_names[i];
		init_waitqueue_head(&w->wait);
		atomic_set(&w->count, 0);
	}

	return 0;
}

int mcd_drm_panel_get_size_mm(struct exynos_panel *ctx,
		unsigned int *width_mm, unsigned int *height_mm)
{
	struct device_node *np;
	unsigned int size_mm[2];

	if (!ctx || !ctx->dev || !ctx->mcd_panel_dev)
		return -ENODEV;

	/* TODO: get width_mm, height_mm from mcd-panel */

	/* temporary get width_mm, height_mm directly */
	np = ctx->mcd_panel_dev->ap_vendor_setting_node;
	if (!np) {
		panel_err(ctx, "mcd_panel ddi-node is null");
		return -EINVAL;
	}

	of_property_read_u32_array(np, "SLSI,size", size_mm, 2);

	*width_mm = size_mm[0];
	*height_mm = size_mm[1];

	panel_info(ctx, "width: %dmm height: %dmm\n", size_mm[0], size_mm[1]);

	return 0;
}

static u32 mcd_drm_panel_get_reset_pos(struct exynos_panel *ctx)
{
	struct device_node *np;
	int ret;
	u32 reg = 0;

	if (!ctx || !ctx->dev || !ctx->mcd_panel_dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return BRIDGE_RESET_LP11_HS;
	}

	np = ctx->mcd_panel_dev->ap_vendor_setting_node;
	if (!np) {
		ret = -EINVAL;
		goto err;
	}

	ret = of_property_read_u32(np, "reset_pos", &reg);
	if (reg >= BRIDGE_RESET_MAX) {
		ret = -ERANGE;
		goto err;
	}

	if (ret)
		reg = BRIDGE_RESET_LP11_HS;

	panel_info(ctx, "reset_pos:(%d)\n", reg);

	return reg;
err:
	panel_err(ctx, "reset_pos: failed %d\n", ret);
	/* default value : BRIDGE_RESET_LP11_HS */
	return BRIDGE_RESET_LP11_HS;
}

static u32 mcd_drm_panel_get_data_lane_cnt(struct exynos_panel *ctx)
{
	struct device_node *np;
	int ret;
	u32 cnt = 0;

	if (!ctx || !ctx->dev || !ctx->mcd_panel_dev) {
		pr_err("%s: invalid ctx\n", __func__);
		return 4;
	}

	np = ctx->mcd_panel_dev->ap_vendor_setting_node;
	if (!np) {
		ret = -ENODEV;
		goto err;
	}

	ret = of_property_read_u32(np, "SLSI,data_lane_cnt", &cnt);
	if (ret)
		goto err;

	if (cnt > MAX_DSIM_DATALANE_CNT) {
		ret = -ERANGE;
		goto err;
	}

	panel_info(ctx, "data_lane_cnt: %d\n", cnt);

	return cnt;
err:
	/* default value : 4(4-lane) */
	panel_info(ctx, "data_lane_cnt: ret %d %d use default value(4)\n", ret, cnt);
	cnt = 4;

	return cnt;
}

struct exynos_panel_desc *
mcd_drm_panel_get_exynos_panel_desc(struct exynos_panel *ctx)
{
	struct panel_display_modes *pdms;
	struct exynos_panel_desc *desc;
	unsigned int width_mm = 0, height_mm = 0;
	struct exynos_panel_mode *epms;
	int i, ret;

	if (!ctx)
		return ERR_PTR(-EINVAL);

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, get_display_mode, &pdms);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel get_display_mode failed %d", ret);
		return ERR_PTR(ret);
	}

	/* create exynos_panel_desc from mcd-panel driver */
	desc = exynos_panel_desc_create_from_panel_display_modes(ctx, pdms);
	desc->reset_pos = mcd_drm_panel_get_reset_pos(ctx);
	desc->data_lane_cnt = mcd_drm_panel_get_data_lane_cnt(ctx);

	/* set width_mm, height_mm on exynos_panel_mode */
	ret = mcd_drm_panel_get_size_mm(ctx, &width_mm, &height_mm);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel get width_mm, height_mm failed %d", ret);
		kfree(desc);
		return ERR_PTR(ret);
	}

	desc->width_mm = width_mm;
	desc->height_mm = height_mm;
	epms = (struct exynos_panel_mode *)desc->modes;
	for (i = 0; i < (int)desc->num_modes; i++) {
		epms[i].mode.width_mm = width_mm;
		epms[i].mode.height_mm = height_mm;
	}

	/* count lp modes, and set doze_supported to true */
	for (i = 0; i < (int)desc->num_modes; i++) {
		if (epms[i].exynos_mode.is_lp_mode) {
			desc->doze_supported = true;
			break;
		}
	}

	return desc;
}

int mcd_drm_panel_probe(struct exynos_panel *ctx)
{
	struct platform_device *pdev;
	struct device_node *np = NULL;
	struct mipi_dsi_device *dsi;
	struct dsim_device *dsim;
	struct panel_adapter adapter = {
		.ctx = ctx,
		.fifo_size = DSIM_PL_FIFO_THRESHOLD,
		.funcs = &mcd_panel_adapter_funcs,
	};
	int ret;
	unsigned int prop_value;

	if (!ctx)
		return -EINVAL;

	init_rwsem(&ctx->panel_drm_state_lock);
	mutex_init(&ctx->probe_lock);
	ctx->panel_drm_state = PANEL_DRM_STATE_DISABLED;

	do {
		np = of_find_compatible_node(np, NULL, "samsung,panel-drv");
		if (!of_property_read_u32(np, "panel,id", &prop_value)) {
			if (prop_value == ctx->id)
				break;
		}
	} while (np);

	if (!np) {
		panel_err(ctx, "panel_drv_%d not found\n", ctx->id);
		return -ENOENT;
	}

	pdev = of_find_device_by_node(np);
	of_node_put(np);
	if (!pdev) {
		panel_err(ctx, "mcd-panel device not found\n");
		return -ENODEV;
	}

	ctx->mcd_panel_dev = (struct panel_device *)platform_get_drvdata(pdev);
	if (!ctx->mcd_panel_dev) {
		panel_err(ctx, "failed to get panel_device\n");
		return -ENODEV;
	}

	dsi = to_mipi_dsi_device(ctx->dev);
	if (!dsi) {
		panel_err(ctx, "invalid dsi\n");
		return -EINVAL;
	}

	dsim = host_to_dsi(dsi->host);
	if (!dsim) {
		panel_err(ctx, "invalid dsim\n");
		return -EINVAL;
	}

	if (!dsim->config.burst_cmd_en) {
		panel_err(ctx, "burst cmd is disabled. write_table is not supported\n");
		mcd_panel_adapter_funcs.write_table = NULL;
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, attach_adapter, &adapter);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel call attach_adapter failed(ret:%d)", ret);
		return ret;
	}

	ret = mcd_drm_drv_wq_init(ctx);
	if (ret < 0) {
		panel_err(ctx, "mcd_panel initialize workqueue failed(ret:%d)", ret);
		return ret;
	}

	queue_delayed_work(ctx->wqs[MCD_DRM_DRV_WQ_PANEL_PROBE].wq,
			&ctx->wqs[MCD_DRM_DRV_WQ_PANEL_PROBE].dwork,
			msecs_to_jiffies(MCD_PANEL_PROBE_DELAY_MSEC));

	return 0;
}

static int panel_command_ctrl_disable(struct drm_panel *panel)
{
	struct exynos_panel *ctx = to_exynos_panel(panel);
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));
	panel_info(ctx, "+\n");
	ret = call_mcd_panel_func(ctx->mcd_panel_dev, sleep_in);
	if (ret < 0) {
		panel_err(ctx, "failed to sleep_in(ret:%d)\n", ret);
		return ret;
	}

	panel_info(ctx, "-\n");

	return 0;
}

static int panel_command_ctrl_unprepare(struct drm_panel *panel)
{
	struct exynos_panel *ctx = to_exynos_panel(panel);
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	panel_info(ctx, "+\n");
	if (is_panel_active(ctx) || is_panel_idle(ctx)) {
		ret = call_mcd_panel_func(ctx->mcd_panel_dev, power_off);
		if (ret < 0)
			panel_err(ctx, "panel power off failed(ret:%d)\n", ret);
	}
	ctx->state = EXYNOS_PANEL_STATE_OFF;
	panel_info(ctx, "-\n");
	return 0;
}

static int panel_command_ctrl_prepare(struct drm_panel *panel)
{
	struct exynos_panel *ctx = to_exynos_panel(panel);
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	panel_info(ctx, "+\n");

	ret = mcd_drm_panel_check_probe(ctx);
	if (ret < 0) {
		panel_err(ctx, "panel probe failed(ret:%d)\n", ret);
		return ret;
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, power_on);
	if (ret < 0) {
		panel_err(ctx, "panel power on failed(ret:%d)\n", ret);
		return ret;
	}

	panel_info(ctx, "-\n");

	return 0;
}

static int panel_command_ctrl_set_brightness(struct exynos_panel *ctx, u16 br, bool sync_path)
{
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	panel_debug(ctx, "+\n");

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, set_brightness, br);

	panel_debug(ctx, "-\n");

	return ret;
}

static void panel_command_ctrl_set_display_mode(struct exynos_panel *ctx,
				const struct exynos_panel_mode *pmode)
{
	int ret;

	ret = mcd_drm_panel_set_display_mode(ctx, pmode);
	if (ret < 0)
		panel_err(ctx, "failed to set display mode\n");
}

static void panel_command_ctrl_set_operation_switch(struct exynos_panel *ctx,
		const struct exynos_panel_mode *pmode)
{
	const struct exynos_display_cmd_set *send_cmds;

	if (!pmode)
		return;

	send_cmds = &pmode->cmd_list[PANEL_MODE_SWITCH_CMDS];
	//exynos_panel_send_sync_command(ctx, send_cmds);
}

static void panel_command_ctrl_mode_set(struct exynos_panel *ctx,
		const struct exynos_panel_mode *pmode, unsigned int flags)
{
	bool panel_lp_mode;
	int ret;
#ifdef CONFIG_DRM_SAMSUNG_AIQE
	struct exynos_aiqe *aiqe;
#endif

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	if (!is_panel_active(ctx) && ctx->state != EXYNOS_PANEL_STATE_IDLE)
		return;

	panel_lp_mode = mcd_drm_panel_is_panel_lp_mode(ctx, ctx->current_mode);
	if (panel_lp_mode) {
		panel_info(ctx, "exit lp mode\n");
		ret = call_mcd_panel_func(ctx->mcd_panel_dev, sleep_out);
		if (ret < 0)
			panel_err(ctx, "sleep out failed(ret:%d)\n", ret);
#ifdef CONFIG_DRM_SAMSUNG_AIQE
		aiqe = panel_adapter_get_aiqe(ctx);
		if (aiqe)
			panel_adapter_send_copr_stat_notify(ctx, &aiqe->copr_stat);
#endif
	}

	if (SEAMLESS_MODESET_MRES & flags || SEAMLESS_MODESET_VREF & flags)
		panel_command_ctrl_set_display_mode(ctx, pmode);
	if (SEAMLESS_MODESET_OPMS & flags)
		panel_command_ctrl_set_operation_switch(ctx, pmode);

	if (panel_lp_mode) {
		ret = mcd_drm_panel_display_on(ctx);
		if (ret < 0)
			panel_err(ctx, "display on failed(ret:%d)\n", ret);
	}
}

static void panel_command_ctrl_lp_mode_set(struct exynos_panel *ctx,
		const struct exynos_panel_mode *pmode)
{
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	if (!is_panel_active(ctx))
		return;

	panel_info(ctx, "enter %dhz LP mode\n", drm_mode_vrefresh(&pmode->mode));

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, doze);
	if (ret < 0)
		panel_err(ctx, "mcd_panel doze failed(ret:%d)", ret);
}

static void panel_command_ctrl_freq_step_change(struct exynos_panel *ctx,
						const struct exynos_freq_step *freq_step)
{
	panel_debug(ctx, "+\n");

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	if (!is_panel_active(ctx) && ctx->state != EXYNOS_PANEL_STATE_IDLE)
		return;

	panel_debug(ctx, "-\n");
}

static int panel_command_ctrl_panel_partial_update(struct exynos_panel *ctx, const struct drm_rect *partial_r)
{
	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	panel_debug(ctx, "%d %d %d %d +\n", partial_r->x1, partial_r->y1, partial_r->x2, partial_r->x2);
	call_mcd_panel_func(ctx->mcd_panel_dev, partial_update, (void*)partial_r);
	panel_debug(ctx, "-\n");
	return 0;
}
static int panel_command_ctrl_is_partial_cmd_available(struct exynos_panel *ctx)
{
	int ret = 0;
	panel_debug(ctx, "+\n");
	ret = call_mcd_panel_func(ctx->mcd_panel_dev, is_partial_cmd_available);
	panel_debug(ctx, "-\n");
	return ret;
}
static int panel_command_ctrl_enable(struct drm_panel *panel)
{
	struct exynos_panel *ctx = to_exynos_panel(panel);
	const struct exynos_panel_mode *pmode = ctx->current_mode;
	const struct exynos_panel_funcs *funcs;
	struct panel_display_mode *pdm;
#ifdef CONFIG_DRM_SAMSUNG_AIQE
	struct exynos_aiqe *aiqe;
#endif
	bool panel_lp_mode;
	int ret;

	WARN_ON(!mutex_is_locked(&ctx->mode_lock));

	if (!pmode) {
		panel_err(ctx, "no current mode set\n");
		return -EINVAL;
	}

	panel_info(ctx, "+\n");

	ret = mcd_drm_panel_check_probe(ctx);
	if (ret < 0)
		return ret;

	panel_lp_mode = mcd_drm_panel_is_panel_lp_mode(ctx, pmode);
	if (!panel_lp_mode) {
		ret = mcd_drm_panel_set_display_mode(ctx, pmode);
		if (ret < 0)
			panel_err(ctx, "failed to set display mode(%s)\n",
					pmode->mode.name);
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, sleep_out);
	if (ret < 0) {
		panel_err(ctx, "failed to sleep_out(ret:%d)\n", ret);
		return ret;
	}
	ctx->state = EXYNOS_PANEL_STATE_ON;

#ifdef CONFIG_DRM_SAMSUNG_AIQE
	aiqe = panel_adapter_get_aiqe(ctx);
	if (aiqe)
		panel_adapter_send_copr_stat_notify(ctx, &aiqe->copr_stat);
#endif

	funcs = ctx->func_set->exynos_panel_func;
	pdm = mcd_drm_panel_epm_to_pdm(ctx, pmode);
	if (!pdm)
		return -EINVAL;

	if (panel_lp_mode && funcs->set_lp_mode)
		funcs->set_lp_mode(ctx, pmode);

	ret = mcd_drm_panel_display_on(ctx);
	if (ret < 0)
		panel_err(ctx, "failed to display_on(ret:%d)\n", ret);

	panel_info(ctx, "-\n");

	return 0;
}

static void panel_command_ctrl_set_clock(struct exynos_panel *ctx, void *arg)
{
	int ret;

	if (!ctx || !arg) {
		pr_err("%s: invalid param\n", __func__);
		return;
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, req_set_clock, arg);
	if (ret < 0)
		panel_err(ctx, "mcd_panel req_set_clock failed %d", ret);
}

static void panel_command_ctrl_set_uevent_recovery_state(struct exynos_panel *ctx, void *arg)
{
	int ret;

	if (!ctx) {
		pr_err("%s: invalid param\n", __func__);
		return;
	}

	ret = call_mcd_panel_func(ctx->mcd_panel_dev, set_uevent_recovery_state, arg);
	if (ret < 0)
		panel_err(ctx, "mcd_panel set_uevent_recovery_state failed %d", ret);
}

static int usdm_exynos_panel_adapter_pre_probe(struct exynos_panel *ctx)
{
	int ret;

	ret = mcd_drm_panel_probe(ctx);
	if (ret < 0) {
		panel_err(ctx, "mcd_drm_panel_probe failed(ret:%d)", ret);
		return ret;
	}

	ctx->desc = mcd_drm_panel_get_exynos_panel_desc(ctx);
	if (IS_ERR_OR_NULL(ctx->desc)) {
		panel_err(ctx, "failed to get exynos_panel_desc (ret:%ld)",
				PTR_ERR(ctx->desc));
		return PTR_ERR(ctx->desc);
	}

	return 0;
}

static int usdm_exynos_panel_adapter_post_probe(struct exynos_panel *ctx)
{
	int ret;

	ret = panel_adapter_create_thread(ctx);
	if (ret < 0) {
		panel_err(ctx, "panel adapter thread creation failed\n");
		return ret;
	}

	return 0;
}

static void usdm_exynos_panel_adapter_remove(struct exynos_panel *ctx)
{
	panel_adapter_destroy_thread(ctx);
}

static const struct drm_panel_funcs usdm_panel_command_ctrl_drm_funcs = {
	.disable = panel_command_ctrl_disable,
	.unprepare = panel_command_ctrl_unprepare,
	.prepare = panel_command_ctrl_prepare,
	.enable = panel_command_ctrl_enable,
	.get_modes = exynos_panel_get_modes,
};

static const struct exynos_panel_funcs usdm_panel_command_ctrl_exynos_funcs = {
	.set_brightness = panel_command_ctrl_set_brightness,
	.set_lp_mode = panel_command_ctrl_lp_mode_set,
	.mode_set = panel_command_ctrl_mode_set,
	.change_freq_step = panel_command_ctrl_freq_step_change,
	.panel_partial_update = panel_command_ctrl_panel_partial_update,
	.is_partial_cmd_available = panel_command_ctrl_is_partial_cmd_available,
	.req_set_clock = panel_command_ctrl_set_clock,
	.set_uevent_recovery_state = panel_command_ctrl_set_uevent_recovery_state,
};

static const struct exynos_panel_adapter_funcs usdm_exynos_panel_adapter_funcs = {
	.pre_probe = usdm_exynos_panel_adapter_pre_probe,
	.post_probe = usdm_exynos_panel_adapter_post_probe,
	.remove = usdm_exynos_panel_adapter_remove,
};

const struct exynos_panel_func_set samsung_panel_command_ctrl = {
	.panel_func = &usdm_panel_command_ctrl_drm_funcs,
	.exynos_panel_func = &usdm_panel_command_ctrl_exynos_funcs,
	.exynos_panel_adatper_func = &usdm_exynos_panel_adapter_funcs,
};

static const struct of_device_id exynos_panel_of_match[] = {
	{ .compatible = "samsung,mcd-panel-samsung-drv", .data = &samsung_panel_command_ctrl },
	{ }
};
MODULE_DEVICE_TABLE(of, exynos_panel_of_match);

static struct mipi_dsi_driver exynos_panel_driver = {
	.probe = exynos_panel_probe,
	.remove = exynos_panel_remove,
	.driver = {
		.name = "mcd-panel-samsung-drv",
		.of_match_table = exynos_panel_of_match,
	},
};
module_mipi_dsi_driver(exynos_panel_driver);

MODULE_SOFTDEP("pre: mcd-panel");
MODULE_AUTHOR("Beobki Jung <beobki.jung@samsung.com>");
MODULE_DESCRIPTION("MIPI-DSI based Samsung panel command control driver");
MODULE_LICENSE("GPL");
