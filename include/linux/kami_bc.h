/* SPDX-License-Identifier: GPL-2.0-only */
/* Draw on the bootloader splash before the display driver is up */
#ifndef _LINUX_KAMI_BC_H
#define _LINUX_KAMI_BC_H

#ifdef CONFIG_KAMI_BREADCRUMBS
void kami_bc(int bar);
void kami_fbcon_early(void);
#else
static inline void kami_bc(int bar) { }
static inline void kami_fbcon_early(void) { }
#endif

#endif
