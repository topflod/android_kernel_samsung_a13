## Enable Camellia OS
BOARD_CAMELLIA_OS_ENABLE := false
#
#Weaver config
BOARD_USES_WEAVER := false

USE_BLOWFISH := true
TEEGRIS_VERSION := 6

PRODUCT_PACKAGES += \
    tzdaemon \
    tzts_daemon \
    libteecl \
    libtzuuid \
    libteecl.vendor \
    libtzuuid.vendor \
    tzapp

PRODUCT_TRUSTZONE_ENABLED := true
PRODUCT_TRUSTZONE_TYPE := exynos9xxx

TEEGRIS_GATEKEEPER_ENABLE := true
PRODUCT_TEEGRIS_TUI_ENABLED := true
PRODUCT_TEEGRIS_TUILL_ENABLED := true

#
# AVB2.0, to tell PackageManager that the system supports Verified Boot(PackageManager.FEATURE_VERIFIED_BOOT)
ifeq ($(BOARD_AVB_ENABLE), true)
PRODUCT_COPY_FILES += \
	frameworks/native/data/etc/android.software.verified_boot.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.verified_boot.xml
endif
ifneq (,$(filter userdebug eng, $(TARGET_BUILD_VARIANT)))
ifeq ($(BOARD_CUSTOS_ENABLE),true)
TARGET_SOC_CUSTOS_BASE := vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/custos
TARGET_COPY_OUT_CUSTOS_TEST := $(TARGET_COPY_OUT_VENDOR)/etc/app/custos_test
CUSTORCH_TEST_CPKS = custorch_cpks.tar.bz2
CUSTORCH_TEST_APPS = custorch_apps.tar.bz2
CUSTORCH_TEST_XML = full_test_8365.xml
CUSTOS_SAMPLE_CPK = rust_hello.cpk
CUSTOS_SAMPLE_CPK2 = rust_hello_2.cpk
# include common test resource for CustOS
PRODUCT_COPY_FILES += \
	$(TARGET_SOC_CUSTOS_BASE)/custhelper:$(TARGET_COPY_OUT_VENDOR)/etc/app/custhelper \
	$(TARGET_SOC_CUSTOS_BASE)/custd:$(TARGET_COPY_OUT_VENDOR)/bin/custd \
	$(TARGET_SOC_CUSTOS_BASE)/custd.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/custd.rc \
	$(TARGET_SOC_CUSTOS_BASE)/libcustorch_clientv2.so:$(TARGET_COPY_OUT_VENDOR)/lib64/libcustorch_clientv2.so \
	$(TARGET_SOC_CUSTOS_BASE)/custorchv2:$(TARGET_COPY_OUT_CUSTOS_TEST)/custorchv2
# include test resource for debug mode CustOS
PRODUCT_COPY_FILES += \
	$(TARGET_SOC_CUSTOS_BASE)/debug/$(CUSTORCH_TEST_APPS):$(TARGET_COPY_OUT_CUSTOS_TEST)/debug/$(CUSTORCH_TEST_APPS) \
	$(TARGET_SOC_CUSTOS_BASE)/debug/$(CUSTORCH_TEST_CPKS):$(TARGET_COPY_OUT_CUSTOS_TEST)/debug/$(CUSTORCH_TEST_CPKS) \
	$(TARGET_SOC_CUSTOS_BASE)/debug/$(CUSTORCH_TEST_XML):$(TARGET_COPY_OUT_CUSTOS_TEST)/debug/$(CUSTORCH_TEST_XML)
# include test resource for release mode CustOS
PRODUCT_COPY_FILES += \
	$(TARGET_SOC_CUSTOS_BASE)/release/$(CUSTORCH_TEST_APPS):$(TARGET_COPY_OUT_CUSTOS_TEST)/release/$(CUSTORCH_TEST_APPS) \
	$(TARGET_SOC_CUSTOS_BASE)/release/$(CUSTORCH_TEST_CPKS):$(TARGET_COPY_OUT_CUSTOS_TEST)/release/$(CUSTORCH_TEST_CPKS) \
	$(TARGET_SOC_CUSTOS_BASE)/release/$(CUSTORCH_TEST_XML):$(TARGET_COPY_OUT_CUSTOS_TEST)/release/$(CUSTORCH_TEST_XML) \
	$(TARGET_SOC_CUSTOS_BASE)/release/$(CUSTOS_SAMPLE_CPK):$(TARGET_COPY_OUT_CUSTOS_TEST)/release/$(CUSTOS_SAMPLE_CPK) \
	$(TARGET_SOC_CUSTOS_BASE)/release/$(CUSTOS_SAMPLE_CPK2):$(TARGET_COPY_OUT_CUSTOS_TEST)/release/$(CUSTOS_SAMPLE_CPK2)
endif
endif
# MobiCore
ifeq ($(BOARD_MOBICORE_ENABLE),true)
PRODUCT_PACKAGES += \
	libteeclient  \
	libMcRegistry \
	mcDriverDaemon \
	TeeService \
	libTeeClient \
	libteeservice_client.trustonic \
	tlcInfo \
	tee-ps \
	TeeClient

PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/exynos/tee/kinibi700_v005
PRODUCT_SOONG_NAMESPACES += vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp
endif
## Gatekeeper
#ifeq ($(BOARD_TEE_GATEKEEPER_ENABLE), false)
#PRODUCT_PACKAGES += \
#	android.hardware.gatekeeper@1.0_dummy-service
#else # TEE GATEKEEPER
#PRODUCT_PACKAGES += \
#	android.hardware.gatekeeper@1.0_tee-service
#PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/$(TARGET_SOC)/TlcTeeGatekeeper
## GateKeeper TA
#PRODUCT_COPY_FILES += \
#        vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/07061000000000000000000000000000.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/07061000000000000000000000000000.tlbin
#endif
## CryptoManager
#PRODUCT_PACKAGES += \
#	tlcmdrv \
## CryptoManager test app for eng build
#ifneq (,$(filter eng, $(TARGET_BUILD_VARIANT)))
#PRODUCT_PACKAGES += \
#	tlcmtest \
#	cm_test
#endif
## CryptoManager - tlcmdrv
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/FFFFFFFFD00000000000000000000016.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/FFFFFFFFD00000000000000000000016.tlbin
## CryptoManager test app for eng build
#ifneq (,$(filter eng, $(TARGET_BUILD_VARIANT)))
## tlcmtest / cm_test
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/04010000000000000000000000000000.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/04010000000000000000000000000000.tlbin \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/06150000000000000000000000000000.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/06150000000000000000000000000000.tlbin \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/cm_test:$(TARGET_COPY_OUT_VENDOR)/etc/app/cm_test
#endif
## RPMB_TA
#PRODUCT_PACKAGES += \
#	tlrpmb
## RPMB test application
#PRODUCT_PACKAGES += \
#	bRPMB
## RPMB TA - tlrpmb
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/09090000070100010000000000000000.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/09090000070100010000000000000000.tlbin
## RPMB Unit Test - bRPMB
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/bRPMB:$(TARGET_COPY_OUT_VENDOR)/etc/app/bRPMB
#ifneq (,$(filter eng, $(TARGET_BUILD_VARIANT)))
## SNVM
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/snvm/4e564d00-1234-4234-89ab-000000000002:$(TARGET_COPY_OUT_VENDOR)/app/snvm/4e564d00-1234-4234-89ab-000000000002 \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/snvm/camellia_tc_nvm_update_tool:$(TARGET_COPY_OUT_VENDOR)/app/snvm/camellia_tc_nvm_update_tool
#endif
#
## TEE Keymint
#ifeq ($(BOARD_TEE_KEYMINT_ENABLE), false)
#PRODUCT_PACKAGES += \
#	android.hardware.security.keymint-service
#else # TEE KEYMINT
#PRODUCT_PACKAGES += \
#       android.hardware.security.keymint@4.0_tee-service
#PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/exynos/tee/ServiceKeymintRust_v4_v005
## CTS require keystore attest key flag in package manager
#PRODUCT_COPY_FILES += \
#	frameworks/native/data/etc/android.hardware.keystore.app_attest_key.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.keystore.app_attest_key.xml \
#	frameworks/native/data/etc/android.software.device_id_attestation.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.device_id_attestation.xml \
#	frameworks/native/data/etc/android.software.credentials.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.credentials.xml \
#
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/0706000000000000000000000000004d.tabin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/0706000000000000000000000000004d.tabin
## Dice Sample Driver
#PRODUCT_COPY_FILES += \
#        vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/07210000000000000000000000000000.drbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/07210000000000000000000000000000.drbin
## Drandroid Driver for keymint
#PRODUCT_COPY_FILES += \
#        vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/07170000000000000000000000000000.drbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/07170000000000000000000000000000.drbin
## SPL for AVB, KeyMint
VENDOR_SECURITY_PATCH := $(PLATFORM_SECURITY_PATCH)
BOOT_SECURITY_PATCH := $(PLATFORM_SECURITY_PATCH)
#endif
# strongbox_keymint_ta
#PRODUCT_COPY_FILES += \
	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/00000000000000000000534258505859.tabin:$(TARGET_COPY_OUT_VENDOR)/app/mcRegistry/00000000000000000000534258505859.tabin
## strongbox_keymint_sa
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/keymint_sa.pkg:$(TARGET_COPY_OUT_VENDOR)/app/mcRegistry/keymint_sa.pkg
# strongbox_keymint_service
#PRODUCT_PACKAGES += \
#	android.hardware.security.keymint@1.0_strongbox-service
# strongbox_keymint_ca
#PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/exynos/ssp/strongbox_keymint
##PRODUCT_PACKAGES += \
#	wait_for_dual_keymint
#
#PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/$(TARGET_SOC_BASE)/see/strongbox_keymint
## PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/exynos/ssp/wait_for_dual_keymint
#
ifeq ($(BOARD_USES_WEAVER),true)
#Weaver
PRODUCT_PACKAGES += \
	android.hardware.weaver@2.0-service
# weaver sa
PRODUCT_COPY_FILES += \
	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/05010000000000000000000000000000.tabin:$(TARGET_COPY_OUT_VENDOR)/app/mcRegistry/05010000000000000000000000000000.tabin
PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/exynos/weaver
endif
#
# Storage: for factory reset protection feature
PRODUCT_PROPERTY_OVERRIDES += \
	ro.frp.pst=/dev/block/by-name/frp
#
## Camellia OS
#ifeq ($(BOARD_CAMELLIA_OS_ENABLE), true)
## STRONG persistent data daemon
#PRODUCT_PACKAGES += \
#	pdataDaemon
#
#PRODUCT_PACKAGES += \
#	libCamellia
#
#PRODUCT_SOONG_NAMESPACES += hardware/samsung_slsi/$(TARGET_SOC_BASE)/see/camellia
#
## Camellia tool for eng build
#ifneq (,$(filter eng, $(TARGET_BUILD_VARIANT)))
#PRODUCT_COPY_FILES += \
#        vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/camellia/cadb:$(TARGET_COPY_OUT_VENDOR)/app/cadb
#endif
#
## Camellia Interface driver
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/ffffffffd000000000000000000001ca.tlbin:$(TARGET_COPY_OUT_VENDOR)/app/mcRegistry/ffffffffd000000000000000000001ca.tlbin
#
#endif # BOARD_CAMELLIA_OS_ENABLE
## Secure DRM related
PRODUCT_PACKAGES += \
	android.hardware.drm@latest-service.clearkey
# WideVine modules
TARGET_BUILD_WIDEVINE := nonupdatable
TARGET_BUILD_WIDEVINE_USE_PREBUILT := true
-include vendor/widevine/libwvdrmengine/apex/device/device.mk
# SecureDRM modules
PRODUCT_PACKAGES += \
	liboemcrypto_modular
# tlwvdrm
PRODUCT_COPY_FILES += \
	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/00060308060501020000000000000000.tabin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/00060308060501020000000000000000.tabin
#
## TUI
#PRODUCT_COPY_FILES += \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/FFFF0000000000000000000000000014.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/FFFF0000000000000000000000000014.tlbin \
#	vendor/samsung_slsi/$(TARGET_SOC_BASE)/secapp/070c0000000000000000000000000000.tlbin:$(TARGET_COPY_OUT_VENDOR)/etc/app/mcRegistry/070c0000000000000000000000000000.tlbin
# AVF
$(call inherit-product, packages/modules/Virtualization/apex/product_packages.mk)
# Halla Hypervisor
ifeq ($(BOARD_HALLA_ENABLE),true)
  PRODUCT_PROPERTY_OVERRIDES += ro.boot.hypervisor.version=Halla
  PRODUCT_PROPERTY_OVERRIDES += ro.boot.hypervisor.vm.supported=0
  PRODUCT_PROPERTY_OVERRIDES += ro.boot.hypervisor.protected_vm.supported=0
endif

# Gatekeeper
ifeq ($(shell secgetspf SEC_PRODUCT_FEATURE_SECURITY_SUPPORT_MDFPP_KEYMASTER), TRUE)
    PRODUCT_PACKAGES += \
        gatekeeper.$(TARGET_SOC)
endif
