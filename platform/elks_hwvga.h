/* ELKS protected-mode hardware VGA handoff. SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ELKSWEB_HWVGA_H
#define ELKSWEB_HWVGA_H

enum ew_kernel_mode { EW_KERNEL_UNKNOWN=-1, EW_KERNEL_REAL, EW_KERNEL_PROTECTED };

int ew_video_kernel_mode(void);
/* Check for a restorable 80x25 VGA console while we own the graphics lock. */
int ew_hwvga_probe(void);
void ew_hwvga_init(void);
void ew_hwvga_restore(void);

#endif
