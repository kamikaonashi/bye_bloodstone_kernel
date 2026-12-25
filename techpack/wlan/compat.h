/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MOONSTONE_WLAN_COMPAT_H
#define MOONSTONE_WLAN_COMPAT_H

#include <linux/string.h>
#include <linux/timer.h>
#include <net/gro.h>
#include <linux/skbuff_ref.h>

/* Keep strlcpy's source-length return contract for the vendor callers. */
static inline size_t wlan_strlcpy(char *dst, const char *src, size_t size)
{
	size_t len = strlen(src);

	if (size) {
		size_t copied = min(len, size - 1);
		memcpy(dst, src, copied);
		dst[copied] = '\0';
	}
	return len;
}
#define strlcpy wlan_strlcpy
#define from_timer timer_container_of
#define del_timer timer_delete
#define del_timer_sync timer_delete_sync
#define destroy_timer_on_stack timer_destroy_on_stack

#endif
