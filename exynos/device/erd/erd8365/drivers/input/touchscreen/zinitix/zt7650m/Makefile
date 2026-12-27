#
# Makefile for the Zinitix Touchscreen driver
#
TARGET = zt7650m_ts

$(TARGET)-objs := zinitix_ts.o zinitix_sysfs.o
obj-$(CONFIG_TOUCHSCREEN_ZINITIX_ZT7650M) += $(TARGET).o

ccflags-y += -Wformat
