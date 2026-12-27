subdir-ccflags-y := -Wformat
obj-$(CONFIG_MUIC_SM5714B)	+= muic_sm5714b.o
muic_sm5714b-y			:= sm5714b-muic.o sm5714b-muic-afc.o
ifeq ($(CONFIG_MUIC_SUPPORT_PDIC), y)
muic_sm5714b-$(CONFIG_MUIC_SM5714B)	+= sm5714b-muic-pdic.o
else 
	ifeq ($(CONFIG_MUIC_SUPPORT_PDIC), m)
	muic_sm5714b-$(CONFIG_MUIC_SM5714B)	+= sm5714b-muic-pdic.o
	endif
endif
