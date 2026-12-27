PRODUCT_PACKAGES += \
    android.hardware.graphics.composer3-service.exynos

ifeq ($(TARGET_BUILD_VARIANT),eng)
PRODUCT_PACKAGES += \
    hwcomposer_unittest
endif

# HWC properties
PRODUCT_PROPERTY_OVERRIDES += \
    vendor.hwc.exynos.vsync_mode=0 \
    debug.hwc.winupdate=1

# HWComposer
BOARD_HWC_VERSION := hwc3
HWC_SKIP_VALIDATE := false
#BOARD_USES_DISPLAYPORT := true
#BOARD_USES_EXTERNAL_DISPLAY_POWERMODE := true
BOARD_USES_DISPLAY_COLOR_INTERFACE := false
BOARD_USES_HWC_CPU_PERF_MODE := false
BOARD_USES_HWC_SERVICES := true
BOARD_USES_HWC_FORCE_GPU := false
ifeq ($(EXYNOS_EMULATOR_SUPPORT), true)
BOARD_DISABLE_WATCHDOG := true
endif

ifeq ($(BOARD_USES_DISPLAY_COLOR_INTERFACE), true)
HWC_SUPPORT_COLOR_TRANSFORM := true
TARGET_USES_DISPLAY_RENDER_INTENTS := true
endif


# DisplayConfig xml
BOARD_DISPLAYCONFIG_VENDOR_XML_PATH := device/samsung/erd8365/displayconfig

ifneq ($(BOARD_DISPLAYCONFIG_VENDOR_XML_PATH),)
PRODUCT_COPY_FILES += $(foreach xml,\
        $(wildcard $(BOARD_DISPLAYCONFIG_VENDOR_XML_PATH)/*.xml),\
        $(xml):$(TARGET_COPY_OUT_VENDOR)/etc/displayconfig/$(notdir $(xml)))
endif

# hw composer property : Properties related to hwc will be defined in hwcomposer_property.mk
$(call inherit-product-if-exists, hardware/samsung_slsi/graphics/base/hwcomposer_property.mk)
