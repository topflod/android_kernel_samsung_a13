# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2022 The Android Open Source Project

model_variant_common_kernel_module_list = [
    # Please add to model variant common kernel drivers
    # Chipset common driver have to add to {PROJECT_NAME}_modules.bzl
]

model_variant_vendor_boot_module_list = [
    # Please add to model variant drivers
    # Chipset common driver have to add to {PROJECT_NAME}_modules.bzl
    "et5917_regulator.ko",
]

model_variant_vendor_dlkm_module_list = [
    # Please add to model variant drivers
    # Chipset common driver have to add to {PROJECT_NAME}_modules.bzl
    "snd-soc-samsung-abox-sync-ipc-aw.ko",
    "snd-soc-smartpa-aw882xx.ko",
    "snd-soc-fs1816.ko",
    "sec_audio_sysfs.ko",
    "sec_audio_debug.ko",
    "exynos_audio.ko",
    "sec_mon_gadget.ko",
    "sec_conn_gadget.ko",
    "sec_dwc3.ko",
]

model_variant_external_module_list = [
    # Please add to model variant drivers
    # Chipset common driver have to add to {PROJECT_NAME}_modules.bzl
]

model_variant_external_dlkm_module_list = [
    # Please add to model variant drivers
    # Chipset common driver have to add to {PROJECT_NAME}_modules.bzl
]

model_variant_ddk_modules_list = [
    # Please add DDK target names
    "//exynos/device/erd/erd8365/sound/soc/samsung/exynos/abox:abox_sync_ipc_aw",
    "//exynos/device/erd/erd8365/sound/soc/codecs/aw882xx:aw88230",
    "//exynos/device/erd/erd8365/sound/soc/codecs/fs1816:fs1816",
    "//exynos/device/erd/erd8365/sound/soc/samsung/exynos:sec_audio_sysfs",
    "//exynos/device/erd/erd8365/sound/soc/samsung/exynos:sec_audio_debug",
    "//exynos/device/erd/erd8365/sound/soc/samsung/exynos:exynos_audio",
    "//exynos/device/erd/erd8365/drivers/regulator/et5917:et5917_regulator",
    "//exynos/device/erd/erd8365/drivers/usb/dwc3:sec_dwc3",
    "//exynos/device/erd/erd8365/drivers/usb/gadget/function:sec_mon_gadget",
    "//exynos/device/erd/erd8365/drivers/usb/gadget/function:sec_conn_gadget",
]
