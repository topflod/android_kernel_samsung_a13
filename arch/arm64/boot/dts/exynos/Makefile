# SPDX-License-Identifier: GPL-2.0
DTC_FLAGS_exynos850-a13 := -@

subdir-y += google

dtb-$(CONFIG_ARCH_EXYNOS) += \
	exynos850-a13.dtb		\
	exynos5433-tm2.dtb		\
	exynos5433-tm2e.dtb		\
	exynos7-espresso.dtb		\
	exynos7885-jackpotlte.dtb	\
	exynos850-e850-96.dtb		\
	exynosautov9-sadk.dtb		\
	exynosautov920-sadk.dtb

# Galaxy A13 overlays for dtbo.img
DTC_FLAGS_a13_eur_open_w00_r00 := -a 8
DTC_FLAGS_a13_eur_open_w00_r06 := -a 8
dtb-$(CONFIG_ARCH_EXYNOS) += a13_eur_open_w00_r00.dtbo a13_eur_open_w00_r06.dtbo
