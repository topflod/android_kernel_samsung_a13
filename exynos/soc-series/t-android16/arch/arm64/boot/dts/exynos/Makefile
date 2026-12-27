# SPDX-License-Identifier: GPL-2.0

dtb-$(CONFIG_SOC_S5E9945) += s5e9945.dtb
dtb-$(CONFIG_SOC_S5E9965) += s5e9965.dtb
dtb-$(CONFIG_SOC_S5E8865) += s5e8865.dtb
dtb-$(CONFIG_SOC_S5E8535) += s5e8535.dtb
dtb-$(CONFIG_SOC_S5E8365) += s5e8365.dtb

ifdef CONFIG_EXYNOS_EMULATOR
dtb-$(CONFIG_SOC_S5E8855) += s5e8855_emul.dtb
dtb-$(CONFIG_SOC_S5E9955) += s5e9955_emul.dtb
else
dtb-$(CONFIG_SOC_S5E9955) += s5e9955.dtb
dtb-$(CONFIG_SOC_S5E8855) += s5e8855.dtb
endif

dtbo-$(CONFIG_SOC_S5E9965) += \
        s5e9965_evt0.dtbo \
        s5e9965_evt1.dtbo

always-y	:= $(dtb-y) $(dtbo-y)
clean-files	:= *.dtb *.dtbo
