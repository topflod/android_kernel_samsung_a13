# The vendor code has printk formats that 5.10 did not check
subdir-ccflags-y += -Wno-format -Wno-format-truncation -Wno-implicit-fallthrough

# SPDX-License-Identifier: GPL-2.0

obj-$(CONFIG_EXYNOS_ASV_ARM)	+= exynos5422-asv.o
obj-$(CONFIG_EXYNOS_CHIPID)	+= exynos_chipid.o
exynos_chipid-y			+= exynos-chipid.o exynos-asv.o

obj-$(CONFIG_EXYNOS_USI)	+= exynos-usi.o

obj-$(CONFIG_EXYNOS_PMU)	+= exynos-pmu.o

obj-$(CONFIG_EXYNOS_PMU_ARM_DRIVERS)	+= exynos3250-pmu.o exynos4-pmu.o \
					exynos5250-pmu.o exynos5420-pmu.o
obj-$(CONFIG_EXYNOS_REGULATOR_COUPLER) += exynos-regulator-coupler.o

obj-$(CONFIG_SAMSUNG_PM_CHECK)	+= s3c-pm-check.o

obj-$(CONFIG_EXYNOS_ACPM)	+= acpm/

# Vendor drivers for the S5E3830 (Galaxy A13)
obj-$(CONFIG_EXYNOS_CHIPID_V2)	+= exynos-chipid_v2.o
obj-$(CONFIG_EXYNOS_PMU_IF)	+= exynos-pmu-if.o
obj-$(CONFIG_ECT)		+= ect_parser/
obj-$(CONFIG_EXYNOS_PM_QOS)	+= pm_qos/
obj-$(CONFIG_EXYNOS_DVFS_MANAGER) += dm/
obj-$(CONFIG_CAL_IF)		+= cal-if/
obj-$(CONFIG_EXYNOS_PD_EL3)	+= exynos-el3_mon.o
obj-$(CONFIG_EXYNOS_PD)		+= exynos-pd.o
obj-$(CONFIG_EXYNOS_PD_DBG)	+= exynos-pd-dbg.o

obj-$(CONFIG_EXYNOS_FLEXPMU_DBG)	+= exynos-flexpmu-dbg.o
obj-$(CONFIG_EXYNOS_PM)		+= exynos-pm.o
obj-$(CONFIG_EXYNOS_DEBUG)	+= debug/
obj-$(CONFIG_EXYNOS_BCM_DBG)	+= exynos-bcm_dbg.o exynos-bcm_dbg-dt.o
obj-$(CONFIG_EXYNOS_REBOOT)	+= exynos-reboot.o
obj-$(CONFIG_USI_V2)		+= usi_v2.o
obj-$(CONFIG_EXYNOS_SEH)	+= exynos-seh.o
obj-$(CONFIG_EXYNOS_SECURE_LOG)	+= exynos-seclog.o
obj-$(CONFIG_EXYNOS_TZASC_FAIL_DETECTOR) += exynos-tzasc.o
obj-$(CONFIG_EXYNOS_SDM)	+= exynos-sdm.o
obj-$(CONFIG_EXYNOS_CPUPM)	+= exynos-cpupm.o
obj-$(CONFIG_EXYNOS_CPUHP)	+= exynos-cpuhp.o
obj-$(CONFIG_EXYNOS_UFCC)	+= exynos-ufcc.o
obj-$(CONFIG_EXYNOS_PERF)	+= xperf/
obj-$(CONFIG_EXYNOS_CONTENT_PATH_PROTECTION) += secmem.o
obj-$(CONFIG_EXYNOS_MODEM_IF) += cpif/
obj-$(CONFIG_EXYNOS_GNSS_IF)	+= gnssif/
obj-$(CONFIG_A13_PD_CHECK)	+= a13-pd-check.o
