ifeq ($(BOARD_USES_EXYNOS_SENSORS_HAL),true)
#copy sensor xml
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.compass.xml \
    device/samsung/erd8365/init.exynos.nanohub.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.exynos.sensorhub.rc \
    frameworks/native/data/etc/android.hardware.sensor.stepcounter.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepcounter.xml \
    frameworks/native/data/etc/android.hardware.sensor.stepdetector.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepdetector.xml \
# Copy CHUB binary files
ifneq ("$(wildcard device/samsung/erd8365/firmware/chub.checked*.bin)", "")
PRODUCT_COPY_FILES += $(foreach image,\
    $(wildcard device/samsung/erd8365/firmware/chub.checked*.bin),\
    $(image):$(TARGET_COPY_OUT_VENDOR)/firmware/$(notdir $(image)))
endif

# Copy CHUB os elf file
ifneq ("$(wildcard device/samsung/erd8365/firmware/chub*.axf)", "")
PRODUCT_COPY_FILES += $(foreach image,\
    $(wildcard device/samsung/erd8365/firmware/chub*.axf),\
    $(image):$(PRODUCT_OUT)/firmware_symbol/$(notdir $(image)))
endif

ifneq ("$(wildcard device/samsung/erd8365/firmware/chub*.map)", "")
PRODUCT_COPY_FILES += $(foreach image,\
    $(wildcard device/samsung/erd8365/firmware/chub*.map),\
    $(image):$(PRODUCT_OUT)/firmware_symbol/$(notdir $(image)))
endif

# SENSORHAL
NANOHUB_SENSORHAL_SENSORLIST := $(LOCAL_PATH)/sensorhal/sensorlist.cpp
NANOHUB_SENSORHAL_NAME_OVERRIDE := sensors.$(TARGET_BOARD_PLATFORM)
SOONG_CONFIG_NAMESPACES += slsi_chub
SOONG_CONFIG_slsi_chub += board
SOONG_CONFIG_slsi_chub_board := erd8365
SOONG_CONFIG_slsi_chub += is_debug
SOONG_CONFIG_slsi_chub += buildTest
SOONG_CONFIG_slsi_chub_is_debug := false
ifneq (,$(filter userdebug eng, $(TARGET_BUILD_VARIANT)))
SOONG_CONFIG_slsi_chub_buildTest := true
else
SOONG_CONFIG_slsi_chub_buildTest := false
endif

ifneq ($(BOARD_USES_EXYNOS_SENSORS_DUMMY), true)
ifeq ($(NANOHUB_SENSORHAL2), true)
PRODUCT_PACKAGES += \
    $(NANOHUB_SENSORHAL_NAME_OVERRIDE) \
    android.hardware.sensors-service.exynos \
    libexynossensor_aidl_impl
else
TARGET_USES_NANOHUB_SENSORHAL := true
PRODUCT_PACKAGES += \
    $(NANOHUB_SENSORHAL_NAME_OVERRIDE) \
    android.hardware.sensors@1.0-impl \
    android.hardware.sensors@1.0-service
endif # NANOHUB_SENSORHAL2

#sensor utilities (only for userdebug and eng builds)
ifneq (,$(filter userdebug eng, $(TARGET_BUILD_VARIANT)))
PRODUCT_PACKAGES += \
    samsung_nanotool \
    sensortest \
    sensortest_rand
endif

else
#Sensor HAL
PRODUCT_PACKAGES += \
    android.hardware.sensors@1.0-impl \
    android.hardware.sensors@1.0-service \
    sensors.$(TARGET_SOC)
endif
endif #BOARD_USES_EXYNOS_SENSORS_HAL
