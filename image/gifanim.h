/* Optional small-GIF iterator for the standalone viewer. SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ELKSWEB_GIFANIM_H
#define ELKSWEB_GIFANIM_H

#include "gif.h"

struct ew_gif_anim;
struct ew_gif_rect { unsigned x, y, w, h; };

/* data remains borrowed until close. Caller owns the resulting RGBI canvas
 * and frees it with ew_gif_free. Returns NULL with the canvas empty for still,
 * over-budget or invalid files, so callers can use the existing first frame. */
struct ew_gif_anim *ew_gif_anim_open(const unsigned char EW_GIF_FAR *data,
                                    unsigned length, struct ew_gif *canvas,
                                    unsigned *delay_ms);
/* 1: canvas updated and dirty is in source pixels, 0: finite animation done,
 * -1: bad frame data. A failed step doesn't change the last displayed canvas. */
int ew_gif_anim_step(struct ew_gif_anim *animation, struct ew_gif *canvas,
                     struct ew_gif_rect *dirty, unsigned *delay_ms);
void ew_gif_anim_close(struct ew_gif_anim *animation);

#endif
