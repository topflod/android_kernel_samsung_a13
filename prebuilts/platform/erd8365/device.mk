#
# Copyright (C) 2023 The Android Open-Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#


include $(LOCAL_PATH)/BoardConfig.mk

# dmd
$(call inherit-product-if-exists, vendor/samsung_slsi/telephony/samsungmobile/modem_logging.mk)

ALLOW_MISSING_DEPENDENCIES := true
PRODUCT_ENFORCE_VINTF_MANIFEST := false
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false
PRODUCT_SHIPPING_API_LEVEL := 36
PRODUCT_SHIPPING_VENDOR_API_LEVEL := 202504
BOARD_BOOT_HEADER_VERSION := 4
BOARD_INIT_BOOT_HEADER_VERSION := 4
BOARD_GKI_NONAB_COMPAT := true
PRODUCT_USE_DYNAMIC_PARTITIONS := true
BOARD_BUILD_SUPER_IMAGE_BY_DEFAULT := true
BOARD_VENDOR_BOOTIMAGE_PARTITION_SIZE := 0x07000000
CONF_PATH_BASE := device/samsung/erd8365/conf
BOARD_USES_SW_GATEKEEPER := true
USE_SWIFTSHADER := false
BOARD_USES_GENERIC_KERNEL_IMAGE := true
BOARD_MOVE_GSI_AVB_KEYS_TO_VENDOR_BOOT := true
# Enable 16k options
ifneq ($(PAGE_16K_SUPPORT), 0)
PRODUCT_16K_DEVELOPER_OPTION := true
endif
PRODUCT_NO_BIONIC_PAGE_SIZE_MACRO := true
PRODUCT_MAX_PAGE_SIZE_SUPPORTED := 16384
PRODUCT_CHECK_PREBUILT_MAX_PAGE_SIZE := true

BOARD_PREBUILTS := device/samsung/$(TARGET_SOC)-prebuilts
TARGET_NO_KERNEL := true
PRODUCT_BUILD_RECOVERY_IMAGE := true
BOARD_PREBUILT_BOOTIMAGE := $(BOARD_PREBUILTS)/boot.img
BOARD_PREBUILT_DTBOIMAGE := $(BOARD_PREBUILTS)/dtbo.img
BOARD_PREBUILT_DTB := $(BOARD_PREBUILTS)/dtb.img
#BOARD_PREBUILT_BOOTLOADER_IMG := $(BOARD_PREBUILTS)/bootloader.img
INSTALLED_DTBIMAGE_TARGET := $(BOARD_PREBUILT_DTB)

BOARD_PREBUILT_KERNEL_MODULES := $(BOARD_PREBUILTS)/modules
BOARD_PREBUILT_KERNEL_MODULES_SYMBOLS := $(BOARD_PREBUILTS)/module_symbols
BOARD_PREBUILT_KUNIT_MODULES := $(BOARD_PREBUILTS)/kunit_modules
BOARD_VENDOR_RAMDISK_FRAGMENTS := dlkm
BOARD_VENDOR_RAMDISK_FRAGMENT.dlkm.KERNEL_MODULE_DIRS := top

# Reordered modules list
BOARD_VENDOR_RAMDISK_KERNEL_MODULES += $(foreach module, $(notdir $(shell cat $(BOARD_PREBUILTS)/modules/modules.order | sed 's/^.*\///')), $(BOARD_PREBUILT_KERNEL_MODULES)/$(module))

# set system dlkm source directory and remove it in copy file list
BOARD_SYSTEM_DLKM_SRC := $(BOARD_PREBUILTS)/system_dlkm_staging
BOARD_SYSTEM_KERNEL_MODULES := $(wildcard $(BOARD_SYSTEM_DLKM_SRC)/*.ko)
BOARD_SYSTEM_KERNEL_MODULES_LOAD := $(shell cat $(BOARD_SYSTEM_DLKM_SRC)/system_dlkm.modules.load)
BOARD_SYSTEM_KERNEL_MODULES_BLOCKLIST_FILE := $(BOARD_SYSTEM_DLKM_SRC)/system_dlkm.modules.blocklist

BOARD_VENDOR_DLKM_SRC := $(BOARD_PREBUILTS)/vendor_dlkm_staging
BOARD_VENDOR_KERNEL_MODULES := $(wildcard $(BOARD_VENDOR_DLKM_SRC)/*.ko)
BOARD_VENDOR_KERNEL_MODULES_LOAD := $(shell cat $(BOARD_VENDOR_DLKM_SRC)/vendor_dlkm.modules.load)
BOARD_VENDOR_KERNEL_MODULES_BLOCKLIST_FILE := $(BOARD_VENDOR_DLKM_SRC)/vendor_dlkm.modules.blocklist

BOARD_RECOVERY_KERNEL_MODULES += $(BOARD_VENDOR_RAMDISK_KERNEL_MODULES)

#BOARD_CUSTOMIMAGES_PARTITION_LIST += exynos_fw
#BOARD_AVB_EXYNOS_FW_IMAGE_LIST := $(BOARD_PREBUILTS)/exynos_fw.img

#EXYNOS_FW_OTA_SCRIPT := $(BOARD_PREBUILTS)/ota_build.sh

# Prepare 16K pagesize vendor modules.
# 1. 16K modules will be loaded in "vendor_boot" only.
# 2. All system_dlkm / vendor_dlkm modules must not be loaded in dlkm stage, but first_stage_init.
#    It means, all dlkm modules must be added to vendor_boot.img
# 3. Those modules must be loaded as "vendor_boot -> system_dlkm -> vendor_dlkm" order and blocklist
#    must be removed from list.

ifeq ($(PRODUCT_16K_DEVELOPER_OPTION), true)
# 16K kenel artifacts
BOARD_KERNEL_PATH_16K := $(BOARD_PREBUILTS)/kernel_16k.prebuilt
BOARD_KERNEL_MODULES_16K_SRC := $(BOARD_PREBUILTS)/modules/16k
16K_KERNEL_MODULE_LIST := $(notdir $(BOARD_VENDOR_RAMDISK_KERNEL_MODULES))
16K_KERNEL_MODULE_LIST += $(notdir $(BOARD_SYSTEM_KERNEL_MODULES_LOAD))
16K_KERNEL_MODULE_LIST += $(notdir $(BOARD_VENDOR_KERNEL_MODULES_LOAD))

16K_DLKM_BLOCK_LIST += $(foreach module,\
	$(shell cat $(BOARD_SYSTEM_KERNEL_MODULES_BLOCKLIST_FILE) | sed 's/blocklist//'),\
	$(module))
16K_DLKM_BLOCK_LIST += $(foreach module,\
	$(shell cat $(BOARD_VENDOR_KERNEL_MODULES_BLOCKLIST_FILE) | sed 's/blocklist//'),\
	$(module))
16K_DLKM_BLOCK_LIST += scsc_bt.ko

BOARD_KERNEL_MODULES_16K += $(foreach module,\
	$(filter-out $(16K_DLKM_BLOCK_LIST), $(16K_KERNEL_MODULE_LIST)),\
	$(BOARD_KERNEL_MODULES_16K_SRC)/$(module))

BOARD_KERNEL_MODULES_LOAD_16K := $(BOARD_KERNEL_MODULES_16K)
endif

PRODUCT_COPY_FILES += $(foreach image,\
	$(filter-out $(BOARD_SYSTEM_DLKM_SRC) $(BOARD_PREBUILT_DTBOIMAGE) \
		     $(BOARD_PREBUILT_BOOTLOADER_IMG) $(BOARD_PREBUILT_DTB) \
		     $(BOARD_PREBUILT_KERNEL_MODULES) $(BOARD_PREBUILT_KERNEL_MODULES_SYMBOLS) \
		     $(BOARD_PREBUILT_BOOTIMAGE) $(BOARD_VENDOR_DLKM_SRC) \
		     $(BOARD_PREBUILT_KUNIT_MODULES) \
		     $(BOARD_KERNEL_MODULES_16K_SRC) \
		     $(BOARD_AVB_EXYNOS_FW_IMAGE_LIST) \
		     $(EXYNOS_FW_OTA_SCRIPT), \
		     $(wildcard $(BOARD_PREBUILTS)/*)),\
	$(image):$(notdir $(image)))

# Bluetooth driver module for 16K. It should be loaded later than vendro_boot.
# This scsc_bt_16k.so will be loaded by init.insmod.sh that triggered in init rc
#PRODUCT_COPY_FILES +=$(BOARD_KERNEL_MODULES_16K_SRC)/scsc_bt.ko:/vendor_dlkm/lib/modules/scsc_bt_16k.ko

# 16K insmod with indivisual build must support to load modules in system_dlkm and vendor_dlkm both.
PRODUCT_COPY_FILES += device/samsung/erd8365/conf/init.insmod.sh:/vendor/bin/init.insmod.sh

PRODUCT_COPY_FILES += $(foreach modules, $(wildcard $(BOARD_PREBUILT_KERNEL_MODULES_SYMBOLS)/*), $(modules):modules_symbols/$(notdir $(modules)))
PRODUCT_COPY_FILES += $(BOARD_PREBUILTS)/init.insmod.vendor_dlkm.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/init.insmod.vendor_dlkm.cfg
PRODUCT_COPY_FILES += $(foreach kunit_files, $(wildcard $(BOARD_PREBUILT_KUNIT_MODULES)/*), $(kunit_files):kunit_modules/$(notdir $(kunit_files)))
PRODUCT_COPY_FILES += device/samsung/erd8365/conf/exynos_boottime.sh:/vendor/bin/exynos_boottime.sh

ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
PRODUCT_DEFAULT_PROPERTY_OVERRIDES += \
	ro.hw_timeout_multiplier=500 \

endif

PRODUCT_VENDOR_PROPERTIES += \
	ro.soc.manufacturer=$(TARGET_SOC_MANUFACTURE) \
	ro.soc.model=$(TARGET_SOC_MODEL)

# Configuration for AB update
ifeq ($(EXYNOS_USE_VIRTUAL_AB),true)
AB_OTA_UPDATER := true
EXYNOS_VIRTUAL_AB_COMPRESSION := true
EXYNOS_KERNEL_DM_SNAPSHOT_AS_MODULE := false		# Current Kernel uses CONFIG_DM_SNAPSHOT=y
AB_OTA_PARTITIONS := \
	vendor \
	boot \
	vendor_boot \
	dtbo \
	vbmeta \
	vbmeta_system \
	vbmeta_vendor \
	vendor_dlkm \
	system_dlkm \
#	exynos_fw \

ifneq ($(WITH_ESSI_64), true)
AB_OTA_PARTITIONS += \
	init_boot \
	system \
	system_ext \
	product \

endif

# Boot Contorl HAL to support AB system
EXYNOS_BOOT_CONTROL_HAL_INTERFACE_TYPE := AIDL
ifeq ($(EXYNOS_BOOT_CONTROL_HAL_INTERFACE_TYPE), HIDL)
EXYNOS_BOOT_CONTROL_HAL_NAME := android.hardware.boot@1.2
PRODUCT_PACKAGES += \
	$(EXYNOS_BOOT_CONTROL_HAL_NAME)-impl-exynos \
	$(EXYNOS_BOOT_CONTROL_HAL_NAME)-impl-exynos.recovery \
	$(EXYNOS_BOOT_CONTROL_HAL_NAME)-service \
	$(EXYNOS_BOOT_CONTROL_HAL_NAME)-service.recovery \

else
PRODUCT_PACKAGES += \
	android.hardware.boot-service.exynos \
	android.hardware.boot-service.exynos_recovery \

endif

PRODUCT_PACKAGES += \
	update_engine \
	update_verifier \
	update_engine_client \

# Recovery Configuration for Virtual AB
# Ignore case for applying AB update with Recovery image
BOARD_EXCLUDE_KERNEL_FROM_RECOVERY_IMAGE :=
BOARD_USES_FULL_RECOVERY_IMAGE :=
BOARD_MOVE_RECOVERY_RESOURCES_TO_VENDOR_BOOT := true
NORMAL_TARGET_COPY_OUT_VENDOR_RAMDISK := $(TARGET_COPY_OUT_VENDOR_RAMDISK)/first_stage_ramdisk
RECOVERY_TARGET_COPY_OUT_VENDOR_RAMDISK := $(TARGET_COPY_OUT_VENDOR_RAMDISK)
TARGET_NO_RECOVERY := true

# Compression option for OTA Package
ifeq ($(EXYNOS_VIRTUAL_AB_COMPRESSION), true)
# Select Compression Package Type
# Option: gz, brotli
PRODUCT_VIRTUAL_AB_COMPRESSION_METHOD := zstd

# To use CONFIG_DM_SNAPSHOT=y in kernel, assign kernel module ko file for dm snapshot can be loaded in first stage ramdisk
ifeq ($(EXYNOS_KERNEL_DM_SNAPSHOT_AS_MODULE), true)
BOARD_GENERIC_RAMDISK_KERNEL_MODULES_LOAD := dm-user.ko
endif
endif

# Userspace Snapshot Merge Feature
PRODUCT_VENDOR_PROPERTIES += ro.virtual_ab.userspace.snapshots.enabled=true
else
# As default AB_OTA_UPDATER is true, set false if we does not use AB
AB_OTA_UPDATER := false

# If Non-AB, then recovery must be exist
BOARD_EXCLUDE_KERNEL_FROM_RECOVERY_IMAGE :=
BOARD_USES_FULL_RECOVERY_IMAGE := true
BOARD_MOVE_RECOVERY_RESOURCES_TO_VENDOR_BOOT :=
NORMAL_TARGET_COPY_OUT_VENDOR_RAMDISK := $(TARGET_COPY_OUT_VENDOR_RAMDISK)/first_stage_ramdisk
RECOVERY_TARGET_COPY_OUT_VENDOR_RAMDISK := $(TARGET_COPY_OUT_VENDOR_RAMDISK)
TARGET_NO_RECOVERY :=
endif

ifeq ($(PRODUCT_16K_DEVELOPER_OPTION), true)
BOARD_16K_OTA_MOVE_VENDOR := true
BOARD_16K_OTA_USE_INCREMENTAL := true
endif

BOARD_INCLUDE_DTB_IN_BOOTIMG := true
BOARD_RAMDISK_OFFSET := 0
BOARD_KERNEL_TAGS_OFFSET := 0
BOARD_DTB_OFFSET := 0

# recovery mode
ifeq ($(EXYNOS_USE_DEDICATED_RECOVERY_IMAGE), true)
PRODUCT_PACKAGES += linker.vendor_ramdisk toolbox.vendor_ramdisk

BOARD_INCLUDE_RECOVERY_DTBO := true
BOARD_RECOVERY_CMDLINE := $(BOARD_BOOTCONFIG)
BOARD_RECOVERY_CMDLINE += $(BOARD_KERNEL_CMDLINE)
BOARD_RECOVERY_MKBOOTIMG_ARGS := \
  --ramdisk_offset $(BOARD_RAMDISK_OFFSET) \
  --tags_offset $(BOARD_KERNEL_TAGS_OFFSET) \
  --header_version 2 \
  --dtb $(INSTALLED_DTBIMAGE_TARGET) \
  --dtb_offset $(BOARD_DTB_OFFSET) \
  --pagesize $(BOARD_FLASH_BLOCK_SIZE) \
  --recovery_dtbo $(BOARD_PREBUILT_DTBOIMAGE) \
  --cmdline "$(BOARD_RECOVERY_CMDLINE)" \

endif
BOARD_MKBOOTIMG_INIT_ARGS := \
  --header_version $(BOARD_INIT_BOOT_HEADER_VERSION)

BOARD_MKBOOTIMG_ARGS := \
  --ramdisk_offset $(BOARD_RAMDISK_OFFSET) \
  --tags_offset $(BOARD_KERNEL_TAGS_OFFSET) \
  --header_version $(BOARD_BOOT_HEADER_VERSION) \
  --dtb $(INSTALLED_DTBIMAGE_TARGET) \
  --dtb_offset 0 \
  --pagesize $(BOARD_FLASH_BLOCK_SIZE)

# init_boot partition size is recommended to be 8MB, it can be larger.
# When this variable is set, init_boot.img will be built with the generic
# ramdisk, and that ramdisk will no longer be included in boot.img.
BOARD_INIT_BOOT_IMAGE_PARTITION_SIZE := 16777216

# Partitions options
BOARD_BOOTIMAGE_PARTITION_SIZE := 0x04000000
BOARD_DTBOIMG_PARTITION_SIZE := 0x00800000

ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := ext4
else
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := erofs
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := erofs
endif

#BOARD_VENDORIMAGE_PARTITION_SIZE := 838860800

ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
BOARD_USERDATAIMAGE_FILE_SYSTEM_TYPE := ext4
else
BOARD_USERDATAIMAGE_FILE_SYSTEM_TYPE := f2fs
endif

#BOARD_SYSTEMIMAGE_PARTITION_SIZE := 3145728000
BOARD_USERDATAIMAGE_PARTITION_SIZE := 11796480000
# Recovery is optional for AB
ifeq ($(EXYNOS_USE_DEDICATED_RECOVERY_IMAGE), true)
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 0x10000000
endif
# If AB system is applied, cache partition does not used
ifneq ($(AB_OTA_UPDATER), true)
BOARD_CACHEIMAGE_PARTITION_SIZE := 69206016
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4
endif

BOARD_SUPER_PARTITION_GROUPS := group_basic

# Dynamic Partitions options
ifeq ($(EXYNOS_USE_VIRTUAL_AB), true)
# Size of Super Partition in AB must be at lease 200% compared to its of Non-AB
BOARD_SUPER_PARTITION_SIZE := 9848225792
BOARD_GROUP_BASIC_SIZE := 9839837184
else
BOARD_SUPER_PARTITION_SIZE := 9848225792
BOARD_GROUP_BASIC_SIZE := 4919918592
endif
ifeq ($(WITH_ESSI_64),true)
BOARD_GROUP_BASIC_PARTITION_LIST := vendor vendor_dlkm system_dlkm
else
BOARD_GROUP_BASIC_PARTITION_LIST := system vendor vendor_dlkm system_dlkm system_ext product
endif

ifeq ($(TARGET_BUILD_VARIANT),eng)
PRODUCT_SET_DEBUGFS_RESTRICTIONS := false
endif

# For incremental filesystem feature
PRODUCT_PROPERTY_OVERRIDES += ro.incremental.enable=yes

# fuse perf
PRODUCT_PROPERTY_OVERRIDES += persist.sys.sec.fuse.perf=true

# control_privapp_permissions
PRODUCT_PROPERTY_OVERRIDES += \
	ro.control_privapp_permissions=enforce

# Use FUSE passthrough
PRODUCT_PRODUCT_PROPERTIES += \
      persist.sys.fuse.passthrough.enable=true

# Enable fuse-bpf
PRODUCT_PRODUCT_PROPERTIES += \
      ro.fuse.bpf.enabled=true

PRODUCT_ENFORCE_RRO_TARGETS := \
	framework-res

# Device Manifest, Device Compatibility Matrix for Treble
# 16K stand alone build will not support some features like soundtrigger
ifeq ($(AB_OTA_UPDATER), true)
DEVICE_MANIFEST_FILE := device/samsung/erd8365/manifest_ab.xml
else
DEVICE_MANIFEST_FILE := device/samsung/erd8365/manifest.xml
endif
DEVICE_MATRIX_FILE := device/samsung/erd8365/compatibility_matrix.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE := device/samsung/erd8365/framework_compatibility_matrix.xml
DEVICE_PACKAGE_OVERLAYS += device/samsung/erd8365/overlay

# Init files
PRODUCT_COPY_FILES += \
	$(CONF_PATH_BASE)/init.s5e8365.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.$(TARGET_SOC).rc

PRODUCT_COPY_FILES += \
	$(CONF_PATH_BASE)/ueventd.s5e8365.rc:$(TARGET_COPY_OUT_VENDOR)/etc/ueventd.rc \
	$(CONF_PATH_BASE)/init.s5e8365.usb.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.$(TARGET_SOC).usb.rc \
	$(CONF_PATH_BASE)/init.recovery.s5e8365.rc:$(TARGET_COPY_OUT_RECOVERY)/root/init.recovery.$(TARGET_SOC).rc

BOOTUP_STORAGE := $(BOARD_USES_BOOT_STORAGE)
ifeq ($(AB_OTA_UPDATER), true)
FSTAB_FILE := fstab.s5e8365.$(BOOTUP_STORAGE).ab
else
FSTAB_FILE := fstab.s5e8365.$(BOOTUP_STORAGE)
endif

COMMON_PATH_BASE := device/samsung/common
PRODUCT_COPY_FILES += \
	$(COMMON_PATH_BASE)/$(FSTAB_FILE):$(TARGET_COPY_OUT_VENDOR)/etc/fstab.$(TARGET_SOC) \
	$(COMMON_PATH_BASE)/$(FSTAB_FILE):$(NORMAL_TARGET_COPY_OUT_VENDOR_RAMDISK)/fstab.$(TARGET_SOC) \

# remove LSI default recovery fstab
#TARGET_RECOVERY_FSTAB := $(CONF_PATH_BASE)/$(FSTAB_FILE)

#PRODUCT_COPY_FILES += \
	$(CONF_PATH_BASE)/init.recovery.s5e8365.rc:$(RECOVERY_TARGET_COPY_OUT_VENDOR_RAMDISK)/init.recovery.$(TARGET_SOC).rc \
	$(CONF_PATH_BASE)/init.s5e8365.usb.rc:$(RECOVERY_TARGET_COPY_OUT_VENDOR_RAMDISK)/etc/init/init.$(TARGET_SOC).usb.rc \
	$(CONF_PATH_BASE)/$(FSTAB_FILE):$(RECOVERY_TARGET_COPY_OUT_VENDOR_RAMDISK)/etc/recovery.fstab

ifeq ($(PRODUCT_16K_DEVELOPER_OPTION), true)
FSTAB_16K_FILE := $(FSTAB_FILE).16k
#TARGET_RECOVERY_FSTAB += $(CONF_PATH_BASE)/$(FSTAB_16K_FILE)
PRODUCT_COPY_FILES += \
	$(CONF_PATH_BASE)/$(FSTAB_16K_FILE):$(TARGET_COPY_OUT_VENDOR)/etc/fstab.$(TARGET_SOC)_16k \
	$(CONF_PATH_BASE)/$(FSTAB_16K_FILE):$(NORMAL_TARGET_COPY_OUT_VENDOR_RAMDISK)/fstab.$(TARGET_SOC)_16k \
	$(CONF_PATH_BASE)/$(FSTAB_16K_FILE):$(TARGET_COPY_OUT_RECOVERY)/root/system/etc/recovery.fstab.$(TARGET_SOC)_16k \

endif

# Support devtools
ifeq ($(TARGET_BUILD_VARIANT),eng)
PRODUCT_PACKAGES += \
	Development
endif

# Filesystem management tools
PRODUCT_PACKAGES += \
	e2fsck

ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
TARGET_RO_FILE_SYSTEM_TYPE ?= ext4
else
TARGET_RO_FILE_SYSTEM_TYPE ?= erofs
endif

PRODUCT_SOONG_NAMESPACES += vendor/samsung_slsi/s5e8365/libs
PRODUCT_COPY_FILES += \
	device/samsung/erd8365/handheld_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/handheld_core_hardware.xml
PRODUCT_COPY_FILES += \
	frameworks/native/data/etc/android.hardware.wifi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.xml \
	frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \

PRODUCT_PACKAGES += \
	android.hardware.health-service.example \
	android.hardware.thermal-service.exynos \

# Include additional device.mk
ifeq ($(BOARD_USES_GENERIC_AIDL_AUDIO), false)
include $(LOCAL_PATH)/include/audio.mk
#include $(LOCAL_PATH)/include/bluetooth.mk
endif
include $(LOCAL_PATH)/include/camera.mk
include $(LOCAL_PATH)/include/gpu.mk
include $(LOCAL_PATH)/include/security.mk
include $(LOCAL_PATH)/include/video.mk
#include $(LOCAL_PATH)/include/npu.mk
include $(LOCAL_PATH)/include/hwc.mk
include $(LOCAL_PATH)/include/wfd.mk
include $(LOCAL_PATH)/include/sf.mk
include $(LOCAL_PATH)/include/sensor.mk
include $(LOCAL_PATH)/include/memtrack.mk
include $(LOCAL_PATH)/include/scaler.mk
include $(LOCAL_PATH)/include/smfc.mk
#include $(LOCAL_PATH)/include/bluetooth.mk
#include $(LOCAL_PATH)/include/wifi.mk

# Bluetooth module init (insmod)
PRODUCT_COPY_FILES += \
    device/samsung/erd8365/conf/init.insmod.bluetooth.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/init.insmod.bluetooth.cfg

# Bluetooth configuration
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.bluetooth.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth.xml \
    hardware/samsung_slsi/libbt/conf/bt_did.conf:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth/bt_did.conf \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth_le.xml

PRODUCT_PACKAGES += \
    android.hardware.bluetooth-service.default \
    android.hardware.bluetooth.audio-impl

# Use 64-bit dex2oat for better dexopt time.
PRODUCT_PROPERTY_OVERRIDES += \
	dalvik.vm.dex2oat64.enabled=true

# enable dexpreopt in eng
# dexpreopt is disabled by default in eng
ifneq (,$(filter eng,$(TARGET_BUILD_VARIANT)))
OVERRIDE_DISABLE_DEXOPT_ALL := false
endif

$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit_only.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_base.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/updatable_apex.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/emulated_storage.mk)
ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
$(call inherit-product, frameworks/native/build/phone-xhdpi-2048-dalvik-heap.mk)
else
$(call inherit-product, frameworks/native/build/phone-xhdpi-6144-dalvik-heap.mk)
endif

$(call inherit-product-if-exists, vendor/samsung_slsi/common/exynos-vendor.mk)

# GMS Applications
ifeq ($(WITH_GMS),true)
GMS_ENABLE_OPTIONAL_MODULES := true
USE_GMS_STANDARD_CONFIG := true
$(call inherit-product-if-exists, vendor/partner_gms/products/gms_64bit_only.mk)
endif

PRODUCT_PACKAGES += \
    hwservicemanager \
    vndservicemanager

PRODUCT_COPY_FILES += \
  device/samsung/erd8365/public.libraries.txt:$(TARGET_COPY_OUT_VENDOR)/etc/public.libraries.txt

ifeq ($(EXYNOS_USE_VIRTUAL_AB),true)
# Previous AOSP guide is to use lunch default make file, it changed from android S
$(call inherit-product, $(SRC_TARGET_DIR)/product/virtual_ab_ota/vabc_features.mk)
endif

# Generic Ramdisk
$(call inherit-product, $(SRC_TARGET_DIR)/product/generic_ramdisk.mk)

# task_profiles: use vendor taskgroup instead of cpu cgroup
PRODUCT_COPY_FILES += \
    device/samsung/erd8365/task_profiles.json:$(TARGET_COPY_OUT_VENDOR)/etc/task_profiles.json

# ART thread stack size
PRODUCT_VENDOR_PROPERTIES += dalvik.vm.threadstacksize?=3m

# Enable USAP pool
PRODUCT_VENDOR_PROPERTIES += dalvik.vm.usap_pool_enabled=true

# PowerHAL
#PRODUCT_SOONG_NAMESPACES += device/samsung/erd8365/power
#PRODUCT_PACKAGES += \
#       android.hardware.power-service.exynos8365 \
#       android.hardware.power.stats-service.exynos8365 \
#       com.android.hardware.power.exynos8365

ifneq ($(BOARD_DISPLAYCONFIG_VENDOR_XML_PATH),)
PRODUCT_COPY_FILES += $(foreach xml,\
       $(wildcard $(BOARD_DISPLAYCONFIG_VENDOR_XML_PATH)/*.xml),\
       $(xml):$(TARGET_COPY_OUT_VENDOR)/etc/displayconfig/$(notdir $(xml)))
endif

# EPIC
PRODUCT_SOONG_NAMESPACES += device/samsung/erd8365/epic
PRODUCT_PACKAGES += \
       epic libems_service libgmc libepic_helper

PRODUCT_COPY_FILES += \
       device/samsung/erd8365/epic/epic.json:$(TARGET_COPY_OUT_VENDOR)/etc/epic.json \
       device/samsung/erd8365/epic/ems.json:$(TARGET_COPY_OUT_VENDOR)/etc/ems.json \
       device/samsung/erd8365/epic/ems_parameter.json:$(TARGET_COPY_OUT_VENDOR)/etc/ems_parameter.json

# Enabled only in ERD and not in SEP
ifneq (,$(findstring erd8365, $(TARGET_PRODUCT)))
PRODUCT_VENDOR_PROPERTIES += \
	vendor.power.touch=1 \
	vendor.power.applaunch=1 \
	vendor.power.applaunchrelease=1 \
	vendor.epic.feature=1
endif

#Epic AIDL
SOONG_CONFIG_NAMESPACES += epic
SOONG_CONFIG_epic := vendor_hint
SOONG_CONFIG_epic_vendor_hint := true

PRODUCT_PACKAGES += \
	vendor.samsung_slsi.hardware.epic \
	vendor.samsung_slsi.hardware.epic-service

# USB HAL
PRODUCT_PACKAGES += \
	android.hardware.usb-service.exynos \
	com.android.future.usb.accessory

# Fastboot HAL
PRODUCT_PACKAGES += \
	fastbootd \
	android.hardware.fastboot

PRODUCT_COPY_FILES += \
	frameworks/native/data/etc/android.hardware.usb.host.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.host.xml \
	frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml

PRODUCT_PROPERTY_OVERRIDES += \
    dev.usbsetting.embedded=on

# Enable USB Device WebCAM
PRODUCT_PRODUCT_PROPERTIES += \
    ro.usb.uvc.enabled=true

ifeq ($(BOARD_USES_GENERIC_AIDL_AUDIO), true)
PRODUCT_PACKAGES += \
    com.android.hardware.audio

PRODUCT_COPY_FILES += \
    device/generic/goldfish/hals/audio/policy/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    device/generic/goldfish/hals/audio/policy/primary_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/primary_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/r_submix_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/r_submix_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_volumes.xml \
    frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_VENDOR)/etc/default_volume_tables.xml \
    frameworks/av/services/audiopolicy/config/bluetooth_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth_audio_policy_configuration_7_0.xml \
    hardware/interfaces/audio/aidl/default/audio_effects_config.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_effects_config.xml
endif

PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \

# Gralloc libs
PRODUCT_PACKAGES += libexynosgraphicbuffer_public

#$(call inherit-product-if-exists, vendor/samsung_slsi/telephony/$(BOARD_USES_SHARED_VENDOR_TELEPHONY)/common/device-vendor.mk)

PRODUCT_COPY_FILES += \
	frameworks/native/data/etc/android.hardware.wifi.passpoint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.passpoint.xml \
	frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \

# WLAN configuration
# device specific wpa_supplicant.conf
#PRODUCT_COPY_FILES += \
#    device/samsung/erd8365/wpa_supplicant.conf:vendor/etc/wifi/wpa_supplicant.conf \
#    device/samsung/erd8365/wifi/p2p_supplicant.conf:vendor/etc/wifi/p2p_supplicant.conf \

#PRODUCT_PROPERTY_OVERRIDES += \
#        wifi.interface=wlan0
#PRODUCT_PROPERTY_OVERRIDES += \
#        wifi.aware.interface=wifi-aware0

# Packages needed for WLAN
# Note android.hardware.wifi@1.0-service is used by HAL interface 1.2
#PRODUCT_PACKAGES += \
#    android.hardware.wifi-service \
#    android.hardware.wifi.supplicant@1.1-service \
#    android.hardware.wifi.offload@1.0-service \
#    dhcpcd.conf \
#    hostapd \
#    wificond \
#    wifilog \
#    wpa_supplicant.conf \
#    wpa_supplicant \
#    wpa_cli \
#    hostapd_cli

#PRODUCT_PACKAGES += \
#    libwifi-hal \
#    libwifi-system \
#    libwifikeystorehal \
#    android.hardware.wifi.supplicant@1.2 \
#    android.hardware.wifi@1.3

# WLAN configuration
PRODUCT_PROPERTY_OVERRIDES += \
        wifi.interface=wlan0
PRODUCT_PROPERTY_OVERRIDES += \
        wifi.aware.interface=wifi-aware0

# BSP Property for Netflix HD
PRODUCT_PROPERTY_OVERRIDES += \
		ro.netflix.bsp_rev=EXYNOS8365-43596-1

## WLBT Logging ##
PRODUCT_PROPERTY_OVERRIDES += \
        persist.vendor.wlbtlog.maxfilesize=50 \
        persist.vendor.wlbtlog.maxfiles=5

$(call inherit-product, device/samsung/erd8365/scsc_wlbt.mk)
$(call inherit-product, vendor/samsung_slsi/scsc_tools/wlbt/device-vendor.mk)
$(call inherit-product-if-exists, vendor/samsung_slsi/bt/btc/btc.mk)

PRODUCT_COPY_FILES += \
        frameworks/native/data/etc/android.hardware.wifi.passpoint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.passpoint.xml \
        frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \

#supplicant configs
#ifneq ($(BOARD_WPA_SUPPLICANT_DRIVER),)
#CONFIG_DRIVER_$(BOARD_WPA_SUPPLICANT_DRIVER) := y
#endif
#WPA_SUPPL_DIR = external/wpa_supplicant_8
#include $(WPA_SUPPL_DIR)/wpa_supplicant/wpa_supplicant_conf.mk
#include $(WPA_SUPPL_DIR)/wpa_supplicant/android.config
PRODUCT_COPY_FILES += \
    device/samsung/erd8365/wifi/init.insmod.wifi.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/wifi/init.insmod.wifi.cfg \
    device/samsung/erd8365/wifi/init.exynos.wifi.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.exynos.wifi.rc

# RAM Plus
ifeq ($(shell secgetspf SEC_PRODUCT_FEATURE_SYSTEM_SUPPORT_RAMPLUS_MODEL_FSTAB), FALSE)
PRODUCT_COPY_FILES += \
	device/samsung/common/fstab.ramplus:vendor/etc/fstab.ramplus
endif

PRODUCT_COPY_FILES += \
	device/samsung/common/init.ramplus.rc:vendor/etc/init/init.ramplus.rc

# Exynos RIL and telephony
$(call inherit-product-if-exists, vendor/samsung_slsi/telephony/common/device-vendor.mk)


## IMSService ##
# IMSService build for both types (source build, prebulit apk/so build).
# Please make sure that only one of both ShannonIms(apk git) shannon-ims(src git) is present in the repo.
# This will be called only if IMSService is building with prebuilt binary for stable branches.
$(call inherit-product-if-exists, packages/apps/ShannonIms/device-vendor.mk)
$(call inherit-product-if-exists, packages/apps/ShannonIms/device-vendor-testauto.mk)
# This will be called only if IMSService is building with source code for dev branches.
$(call inherit-product-if-exists, vendor/samsung_slsi/ims/shannon-ims/device-vendor.mk)

# Exynos IWLAN related services
#$(call inherit-product-if-exists, vendor/samsung_slsi/ims/shannon-qns/device-vendor.mk)
#$(call inherit-product-if-exists, vendor/samsung_slsi/ims/shannon-iwlan/device-vendor.mk)
#$(call inherit-product-if-exists, vendor/samsung_slsi/ims/packetrouter/device-vendor.mk)
$(call inherit-product-if-exists, external/strongswan/device-vendor.mk)

# Camera hwcorelibs : libexynosgdc, libHDRMetaGenerator, libvra, ...
$(call inherit-product-if-exists, vendor/samsung_slsi/exynos/camera/wnc/hwcorelib/hwcorelibs.mk)
