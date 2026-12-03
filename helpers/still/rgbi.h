/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef WEBNX_RGBI_H
#define WEBNX_RGBI_H
#define RGBI_WIDTH 160
enum rgbi_mode { RGBI_EXACT, RGBI_ORDERED, RGBI_DIFFUSE };
/* Per-decoder preview context, one image at a time. Pass display y for
 * stable animation dither; diffusion expects consecutive rows in input
 * storage order (BMP can be bottom-up). */
int rgbi_begin(unsigned width, enum rgbi_mode mode);
void rgbi_row(const unsigned char *source, unsigned char *index, unsigned y);
extern const unsigned char rgbi_colors[16][3];
#endif
