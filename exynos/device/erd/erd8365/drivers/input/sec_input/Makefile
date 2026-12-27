TARGET = sec_common_fn

$(TARGET)-objs := sec_input.o sec_input_irq.o sec_input_report.o sec_input_uevent.o spu-sign-verify.o \
                  sec_ts_stui.o sec_input_parsedt.o sec_input_cmd.o sec_input_ioctl.o sec_input_mode.o sec_ts.o \
                  sec_input_interface.o sec_input_sysfs.o sec_ts_sysfs.o sec_ts_active_handler.o

ifneq ($(filter y m, $(CONFIG_SEC_DEBUG_TSP_LOG)),)
  $(TARGET)-objs += sec_input_log.o
endif
ifneq ($(filter y m, $(CONFIG_INPUT_TOUCHSCREEN_TCLMV2)),)
  $(TARGET)-objs += sec_tclm_v2.o
endif
ifneq ($(filter y m, $(CONFIG_INPUT_SEC_SECURE_TOUCH)),)
  $(TARGET)-objs += sec_secure_touch.o
endif
ifneq ($(filter y m, $(CONFIG_INPUT_SEC_TRUSTED_TOUCH)),)
  $(TARGET)-objs += sec_trusted_touch.o
endif
ifneq ($(filter y m, $(CONFIG_TOUCHSCREEN_DUMP_MODE)),)
  $(TARGET)-objs += sec_input_dumpkey.o
endif
ifneq ($(filter y m, $(CONFIG_SEC_INPUT_RAWDATA)),)
  $(TARGET)-objs += sec_ts_rawdata.o
endif
ifneq ($(filter y m, $(CONFIG_SEC_INPUT_MULTI_DEVICE)),)
  $(TARGET)-objs += sec_ts_fold_handler.o
endif
ifneq ($(filter y m, $(CONFIG_SEC_INPUT_ACTIVEPEN)),)
  $(TARGET)-objs += sec_ts_activepen.o
endif
obj-$(CONFIG_INPUT_SEC_INPUT) += $(TARGET).o

# sec_input_notifier need to be separated to avoid dependency cycle error by other modules
obj-$(CONFIG_INPUT_SEC_NOTIFIER) += sec_input_notifier.o

ccflags-y += -Wformat
