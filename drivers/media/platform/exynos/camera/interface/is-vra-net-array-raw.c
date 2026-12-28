// SPDX-License-Identifier: GPL-2.0
// SPDX-FileCopyrightText: The LineageOS Project
/* Not linked into the kernel: the Makefile takes the array out and packs it */
#include <linux/build_bug.h>
#include "is-vra-net-array-v3_2.h"
#include "is-vra-net-array.h"

static_assert(sizeof(vra_network_array) == VRA_NET_ARRAY_SIZE);
