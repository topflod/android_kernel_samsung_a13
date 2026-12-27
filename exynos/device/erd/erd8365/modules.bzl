# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2022 The Android Open Source Project
load("//build/kernel/kleaf:kernel.bzl", "kernel_module")
load("@bazel_skylib//lib:selects.bzl", "selects")
load("//exynos/soc-series/t-android16:s5e8365_modules.bzl",
    "get_soc_vendor_boot_modules_list",
    "get_soc_vendor_dlkm_modules_list",
    "get_soc_vendor_dlkm_blocklist",
    "get_soc_system_dlkm_blocklist",
    "get_soc_vendor_kunit_test_list",
)
load(":model_variant_modules.bzl",
    "model_variant_common_kernel_module_list",
    "model_variant_vendor_boot_module_list",
    "model_variant_vendor_dlkm_module_list",
    "model_variant_external_module_list",
    "model_variant_external_dlkm_module_list",
    "model_variant_ddk_modules_list",
)
load(":lego_modules.bzl", "lego_kconfig", "lego_modpath", "lego_ko_list")

_FACTORY_MODULE_LIST = [
    "sec_reloc_gpio.ko",
]

_FACTORY_DDK_MODULE_LIST = [
    "//exynos/external-modules/bsp/factory/src:sec_reloc_gpio",
]

def get_factory_module_list():
    return _FACTORY_MODULE_LIST

def get_factory_ddk_module_list():
    return select({
        "//exynos/external-modules/bsp/factory/src:factory_build": _FACTORY_DDK_MODULE_LIST,
        "//conditions:default": [],
    })

# Add DDK Kconfigs
def get_erd8365_ddk_modules_kconfig():
    ddk_modules_kconfig_list = [
        "//exynos/device/erd/erd8365/sound/soc/samsung/exynos:exynos_audio.kconfig",
        "//exynos/external-modules/bsp/factory/src:bsp_factory.kconfig",
        "//exynos/device/erd/erd8365/sound/soc/samsung/exynos/abox:device_abox.kconfig",
        "//exynos/device/erd/erd8365/sound/soc/codecs/fs1816:fs1816.kconfig",
        "//exynos/device/erd/erd8365/sound/soc/codecs/aw882xx:aw882xx.kconfig",
        "//exynos/device/erd/erd8365/drivers/usb/gadget/function:sec_gadget.kconfig",
        "//exynos/device/erd/erd8365/drivers/usb/dwc3:sec_dwc3.kconfig",
	"//exynos/device/erd/erd8365/drivers/usb/misc:sec_usb_misc.kconfig",
        "//exynos/device/erd/erd8365/drivers/regulator/et5917:et5917_regulator.kconfig",
        "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pm.kconfig",
        "//exynos/device/erd/erd8365/drivers/ufs/host:ufs_sec.kconfig",
        "//exynos/device/erd/erd8365/drivers/md:dm-verity-debug.kconfig",
        "//exynos/device/erd/erd8365/drivers/mmc/host:mmc_sec.kconfig",
        "//exynos/device/erd/erd8365/drivers/camera:camera.kconfig",
        "//exynos/device/erd/erd8365/drivers/leds:leds.kconfig",
        "//exynos/device/erd/erd8365/drivers/tee/tzdev:tzdev.kconfig",
        "//exynos/device/erd/erd8365/drivers/tee/tui:tuihw.kconfig",
        "//exynos/device/erd/erd8365/block:blk-sec.kconfig",
    ] + lego_kconfig
    return ddk_modules_kconfig_list

# Add DDK module names
__ERD8365_DDK_MODULES_LIST = [
    "//exynos/external-modules/bsp/sec_key_notifier/6.12:sec_key_notifier",
    "//exynos/external-modules/bsp/sec_crash_key_user/6.12:sec_crash_key_user",
    "//exynos/external-modules/bsp/sec_hard_reset_hook/6.12:sec_hard_reset_hook",
    "//exynos/external-modules/bsp/class:sec_class",
    "//exynos/external-modules/bsp/sec_bootstat/6.12:sec_bootstat",
    "//exynos/external-modules/bsp/reboot/6.12:sec_reboot",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_mode",
    "//exynos/external-modules/bsp/debug/6.12:softdog_ext",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_dprt",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_base_early",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_base",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_softdog",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_stacktrace",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_wdd_info",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_test",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_dtask",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_extra_info",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_hardlockup_info",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_sched_info",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_sched_report",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_kerror_report",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_dprm",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_reset_reason",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_hw_param",
    "//exynos/external-modules/bsp/debug/6.12:sec_debug_slab_info",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pm_debug",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pm_cpupm",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pm_tmu",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pm_regulator",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_thermistor",
    "//exynos/device/erd/erd8365/drivers/samsung/pm:sec_pmic_abc",
    "//exynos/device/erd/erd8365/drivers/ufs/host:ufs_sec",
    "//exynos/device/erd/erd8365/drivers/mmc/host:mmc_sec",
    "//exynos/device/erd/erd8365/drivers/camera:is-vendor-interface",
    "//exynos/device/erd/erd8365/drivers/leds:leds-sm5714b",
    "//exynos/device/erd/erd8365/drivers/tee/tzdev:tzdev",
    "//exynos/device/erd/erd8365/drivers/tee/tui:tuihw",
    "//exynos/device/erd/erd8365/drivers/tee/tui:tuihw-inf",
    "//exynos/device/erd/erd8365/block:blk-sec-common",
    "//exynos/device/erd/erd8365/block:blk-sec-stats",
    "//exynos/device/erd/erd8365/block:blk-sec-wb",
    "//exynos/device/erd/erd8365/block:ssg",
    "//exynos/device/erd/erd8365/drivers/md:dm-verity-debug",
    "//exynos/device/erd/erd8365/drivers/md:alta_bigdata",
    "//exynos/device/erd/erd8365/drivers/usb/misc:sec_lvstest",
] + lego_modpath

__ERD8365_DDK_DEV_MODULES_LIST = [
]

def get_erd8365_ddk_dev_modules_list():
    return selects.with_or({
                ("//exynos/soc-series/common:userdebug_build","//exynos/soc-series/common:eng_build"): __ERD8365_DDK_DEV_MODULES_LIST,
                "//conditions:default": [],
            })

def get_erd8365_ddk_modules_list():
    ddk_modules_list = []
    ddk_modules_list += __ERD8365_DDK_MODULES_LIST
    ddk_modules_list += get_erd8365_ddk_dev_modules_list()
    ddk_modules_list += model_variant_ddk_modules_list
    ddk_modules_list += get_factory_ddk_module_list()
    return ddk_modules_list

# common_kernel's module. In vendor_boot.
_COMMON_KERNEL_MODULE_LIST = [
    "crypto/twofish_common.ko",
    "crypto/twofish_generic.ko",
    "drivers/gpu/drm/display/drm_display_helper.ko",
]

_COMMON_KERNEL_VENDOR_DLKM_MODULE_LIST = [
	"net/wireless/cfg80211.ko",
	"drivers/net/phy/smsc.ko",
	"drivers/net/usb/smsc75xx.ko",
	"drivers/net/usb/smsc95xx.ko",
]

# vendor_boot modules. In vendor_boot
_VENDOR_MODULE_LIST = [
    "sec_key_notifier.ko",
    "sec_crash_key_user.ko",
    "sec_hard_reset_hook.ko",
    "sec_class.ko",
    "sec_bootstat.ko",
    "sec_reboot.ko",
    "sec_debug_mode.ko",
    "softdog.ko",
    "sec_debug_dprt.ko",
    "sec_debug_base_early.ko",
    "sec_debug.ko",
    "sec_debug_softdog.ko",
    "sec_debug_stacktrace.ko",
    "sec_debug_wdd_info.ko",
    "sec_debug_test.ko",
    "sec_debug_dtask.ko",
    "sec_debug_extra_info.ko",
    "sec_debug_hardlockup_info.ko",
    "sec_debug_sched_info.ko",
    "sec_debug_sched_report.ko",
    "sec_debug_kerror_report.ko",
    "sec_debug_dprm.ko",
    "sec_debug_reset_reason.ko",
    "sec_debug_hw_param.ko",
    "sec_debug_slab_info.ko",
    "ufs_sec.ko",
    "mmc_sec.ko",
    "tzdev.ko",
    "tuihw.ko",
    "tuihw-inf.ko",
    "blk-sec-common.ko",
    "blk-sec-stats.ko",
    "blk-sec-wb.ko",
    "ssg.ko",
	"dm-verity-debug.ko",
    "alta_bigdata.ko",
] + lego_ko_list

# Only for debug/developement. In vendor_boot
_VENDOR_DEV_MODULE_LIST = [
]

# Only for debug/developement. In vendor_dlkm
_VENDOR_DEV_DLKM_MODULE_LIST = [
]

# In vendor_dlkm
_VENDOR_DLKM_MODULE_LIST = [
    "sec_ts.ko",
    "sec_pm_debug.ko",
    "sec_pm_cpupm.ko",
    "sec_pm_tmu.ko",
    "sec_pm_regulator.ko",
    "sec_thermistor.ko",
    "sec_pmic_abc.ko",
    "is-vendor-interface.ko",
    "leds-sm5714b.ko",
    "sec_lvstest.ko",
]

# In vendor_dlkm
_VENDOR_DLKM_BOOT_COMPLETE_MODULE_LIST = [
]

# In system_dlkm blocklist
_SYSTEM_DLKM_BLOCKLIST = [
    # For system_dlkm blocklist
]

# In vendor_dlkm blocklist
_VENDOR_DLKM_BLOCKLIST = [
    # For vendor_dlkm blocklist
]

# external-modules. In vendor_boot
_EXTERNAL_MODULE_LIST = [
]

_VENDOR_KUNIT_TEST_LIST = [
]

# external-modules. In vendor_dlkm
_EXTERNAL_MODULE_IN_DLKM_LIST = [
]

# external-modules. In vendor_dlkm
_EXTERNAL_MODULE_BOOT_COMPLETE_IN_DLKM_LIST = [
]

def get_erd8365_kunit_test_list(variant = None):
    modules_list = []
    if variant != "user":
        modules_list += _VENDOR_KUNIT_TEST_LIST
    return modules_list

def get_erd8365_system_dlkm_blocklist():
    modules_list = []
    modules_list += _SYSTEM_DLKM_BLOCKLIST
    return modules_list

def get_erd8365_vendor_dlkm_blocklist():
    modules_list = []
    modules_list += _VENDOR_DLKM_BLOCKLIST
    return modules_list

def get_erd8365_vendor_dlkm_modules_list(variant = None):
    modules_list = []
    modules_list += _VENDOR_DLKM_MODULE_LIST
    modules_list += _VENDOR_DLKM_BOOT_COMPLETE_MODULE_LIST
    modules_list += get_erd8365_vendor_dlkm_blocklist()
    if variant != "user":
        modules_list += _VENDOR_DEV_DLKM_MODULE_LIST
    modules_list += model_variant_vendor_dlkm_module_list
    return modules_list

# All modules built from common_kernel
def get_common_kernel_modules_list():
    modules_list = []
    modules_list += _COMMON_KERNEL_MODULE_LIST
    modules_list += _COMMON_KERNEL_VENDOR_DLKM_MODULE_LIST
    modules_list += model_variant_common_kernel_module_list
    return modules_list


def get_erd8365_vendor_boot_modules_list(variant = None):
    modules_list = []
    modules_list += _VENDOR_MODULE_LIST
    if variant != "user":
        modules_list += _VENDOR_DEV_MODULE_LIST
    modules_list += model_variant_vendor_boot_module_list
    return modules_list


# All modules included in vendor boot
def get_all_vendor_boot_modules_list(variant = None):
    modules_list = []
    modules_list += get_erd8365_vendor_boot_modules_list(variant)
    modules_list += get_soc_vendor_boot_modules_list(variant)
    modules_list += _COMMON_KERNEL_MODULE_LIST
    modules_list += _EXTERNAL_MODULE_LIST
    modules_list += model_variant_common_kernel_module_list
    modules_list += model_variant_external_module_list
    return modules_list

def get_all_system_dlkm_blocklist():
    modules_list = []
    modules_list += get_soc_system_dlkm_blocklist()
    modules_list += get_erd8365_system_dlkm_blocklist()
    return modules_list

# All vendor_dlkm blocklist included in vendor_boot
def get_all_vendor_dlkm_blocklist():
    modules_list = []
    modules_list += get_soc_vendor_dlkm_blocklist()
    modules_list += get_erd8365_vendor_dlkm_blocklist()
    return modules_list

def get_all_kunit_test_list(variant = None):
    modules_list = []
    modules_list += get_soc_vendor_kunit_test_list(variant)
    modules_list += get_erd8365_kunit_test_list(variant)
    return modules_list


# All modules included in soc_vendor_dlkm
def get_all_vendor_dlkm_modules_list(variant = None):
    modules_list = []
    modules_list += _COMMON_KERNEL_VENDOR_DLKM_MODULE_LIST
    modules_list += get_soc_vendor_dlkm_modules_list(variant)
    modules_list += get_erd8365_vendor_dlkm_modules_list(variant)
    modules_list += _EXTERNAL_MODULE_IN_DLKM_LIST
    modules_list += model_variant_external_dlkm_module_list
    return modules_list

# All modules built from this directory
def get_erd8365_vendor_modules_list(variant = None):
    modules_list = []
    modules_list += get_erd8365_vendor_boot_modules_list(variant)
    modules_list += get_erd8365_vendor_dlkm_modules_list(variant)
    modules_list += get_erd8365_kunit_test_list(variant)
    return modules_list

def define_erd8365_module(variant = None):
    MODULE_OUTS = get_erd8365_vendor_modules_list(variant)
    if MODULE_OUTS:
        kernel_module(
            name = "erd8365_module.{}".format(variant),
             srcs = [
                ":exynos.erd8365_sources",
            ],
            outs = MODULE_OUTS,
            kernel_build = "//exynos/soc-series/common:exynos_kernel_build",
            visibility = [
                "//exynos/device:__subpackages__",
            ],
        )

def register_erd8365_module():
    define_erd8365_module("eng")
    define_erd8365_module("userdebug")
    define_erd8365_module("user")
