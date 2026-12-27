# SPDX-License-Identifier: GPL-2.0

KG_TARGET_INCLUDE_DIR = $(srctree)/crypto/asymmetric_keys

ifdef CONFIG_TZDEV
  ifeq ($(CONFIG_TZDEV),m)
    KG_TARGET_INCLUDE_DIR += $(srctree)/drivers/misc/tzdev/include
    KG_TARGET_INCLUDE_DIR += $(srctree)/../exynos/device/mx/mx9955/drivers/tee/tzdev/include
  endif
endif

KG_INCLUDE_DIR += $(foreach dir, $(KG_TARGET_INCLUDE_DIR), $(if $(wildcard $(dir)), -I$(dir)))

$(warning "srctree: $(srctree)")
$(warning "KG_TARGET_INCLUDE_DIR: $(KG_TARGET_INCLUDE_DIR)")
$(warning "KG_INCLUDE_DIR: $(KG_INCLUDE_DIR)")
ccflags-y += $(KG_INCLUDE_DIR)

kg_drv-y := kg_main.o kg_key_info.o kg_resource_control.o kg_resource_memory.o kg_ta_call.o kg_dr.o kg_x509_cert.o kg_kernel_api.o kg_netlink.o
kg_drv-$(CONFIG_KG_LOG)	+= kg_log.o
kg_drv-$(CONFIG_QSEECOM_PROXY) += kg_ta_qsee.o
kg_drv-$(CONFIG_TZDEV) += kg_ta_tzdev.o
kg_drv-$(CONFIG_KG_RESOURCE_CPU) += kg_resource_cpu.o

obj-$(CONFIG_KG_DRV)	+= kg_drv.o
