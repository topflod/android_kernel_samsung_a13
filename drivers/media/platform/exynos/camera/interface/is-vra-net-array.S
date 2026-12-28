/* SPDX-License-Identifier: GPL-2.0 */
/* SPDX-FileCopyrightText: The LineageOS Project */
#include <linux/linkage.h>

	.section .rodata, "a"
	.balign 8
SYM_DATA_START(vra_net_array_zst)
	.incbin VRA_NET_ARRAY_ZST
SYM_DATA_END_LABEL(vra_net_array_zst, SYM_L_GLOBAL, vra_net_array_zst_end)
