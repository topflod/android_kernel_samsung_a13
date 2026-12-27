# Camera HAL
build_skip_projects :=

BOARD_CAMERA_HAL_TARGET := TB7

HAL_NAME := $(BOARD_CAMERA_HAL_TARGET)

ifeq ($(filter $(build_skip_projects), $(TARGET_PRODUCT)),)
ifneq ($(filter WNC, $(BOARD_CAMERA_HAL_TARGET)),)
HAL_NAME := wnc
endif

# Copy Camera HAL PlugIn Libraries
include vendor/samsung_slsi/exynos/camera/$(HAL_NAME)/common/camera.mk

ifneq ($(filter a18x% a18k%, $(TARGET_PRODUCT)),)
PRODUCT_PACKAGES += \
    libuniplugin \
    libvideobeauty_interface \
    lib_supernight_interface \
    libhypermotion_interface \
    liblivefocus_preview_interface \
    liblivefocus_preview_engine \
    liblivefocus_capture_interface \
    libeis_interface
endif

ifneq ($(filter a18x% a18k%, $(TARGET_PRODUCT)),)
PRODUCT_PACKAGES += \
    libpiqp_sparse
endif

ifneq ($(filter WNC, $(BOARD_CAMERA_HAL_TARGET)),)
# Copy ICPUFW
include hardware/samsung_slsi/ispcpu/IcpuCopy.mk
else ifneq ($(filter TB7, $(BOARD_CAMERA_HAL_TARGET)),)
# Copy ICPUFW
include vendor/samsung_slsi/exynos/camera/$(HAL_NAME)/mcd/Interface/VendorPrebuilt/N20/camera.mk
else
include vendor/samsung_slsi/exynos/camera/$(HAL_NAME)/mcd/Interface/VendorPrebuilt/$(HAL_NAME)/camera.mk
endif

# Copy FIMC_IS DDK Libraries
ifneq ($(filter WNC, $(BOARD_CAMERA_HAL_TARGET)),)
include vendor/samsung_slsi/exynos/camera/wnc/rta/copy_setfile.mk
endif

PRODUCT_PACKAGES += \
    vendor.samsung.hardware.camera.provider-service_64 \
    camera.$(TARGET_SOC)
else
    $(warning "Build skipped for TARGET_PRODUCT: $(TARGET_PRODUCT)")
    BOARD_CAMERA_HAL_TARGET := xxx
endif

PRODUCT_COPY_FILES += \
	frameworks/native/data/etc/android.hardware.camera.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.xml \
	frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
	frameworks/native/data/etc/android.hardware.camera.autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.autofocus.xml \
	frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml

# Camera
PRODUCT_COPY_FILES += \
    device/samsung/erd8365/media_profiles.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_profiles_V1_0.xml
