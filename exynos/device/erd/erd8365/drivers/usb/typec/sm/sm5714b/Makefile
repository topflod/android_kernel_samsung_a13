#
# Makefile for sm5714b devices
#
subdir-ccflags-y := -Wformat
obj-$(CONFIG_PDIC_SM5714B)		+= pdic_sm5714b.o
pdic_sm5714b-y		:= sm5714b_typec.o
pdic_sm5714b-$(CONFIG_BATTERY_SAMSUNG)	+= sm5714b_policy.o sm5714b_pd.o
