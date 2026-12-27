/*
 *
 * Copyright (C) 2024 Samsung Electronics. All rights reserved.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program;
 *
 */
//#define FEATURE_SNVM_WAKELOCK

#define SNVM_MAGIC 0xED
#define SNVM_SET_DBG _IOW(SNVM_MAGIC, 0x02, unsigned long)

