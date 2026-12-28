/* SPDX-License-Identifier: GPL-2.0 */
/* SPDX-FileCopyrightText: The LineageOS Project */
#ifndef IS_VRA_NET_ARRAY_H
#define IS_VRA_NET_ARRAY_H

/* size of vra_network_array in is-vra-net-array-v3_2.h, checked in is-vra-net-array-raw.c */
#define VRA_NET_ARRAY_SIZE	3682180

/* the same, packed with zstd */
extern const unsigned char vra_net_array_zst[], vra_net_array_zst_end[];

#endif
