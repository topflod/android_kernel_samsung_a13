# Sensor Hub HAL
ifneq ($(filter a18%, $(TARGET_PRODUCT)),)
SHUB_FIRMWARE_NAME := a18
endif

PRODUCT_PACKAGES += \
	android.hardware.sensors-service.multihal \
	libsensorndkbridge

PRODUCT_PACKAGES += \
	sensors.sensorhub \
	sensors.inputvirtual

PRODUCT_COPY_FILES += \
	device/samsung/erd8365/sensorhub/init.sensorhub.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.sensorhub.rc

PRODUCT_COPY_FILES += \
	device/samsung/erd8365/firmware/sensorhub/shub_telos_$(SHUB_FIRMWARE_NAME).bin:$(TARGET_COPY_OUT_VENDOR)/firmware/chub.checked.bin