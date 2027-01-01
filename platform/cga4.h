/* SPDX-License-Identifier: GPL-2.0-or-later */
/* CGA mode 4: two interleaved banks, four pixels per byte.
 * Map the browser's RGBI palette to black, cyan, magenta and white. */
static const unsigned char cga_palette[16] = {
    0, 2, 1, 1, 2, 2, 2, 3, 0, 2, 1, 1, 2, 2, 1, 3
};

/* Palette 0 with blue background. Ink 4 mixes blue and yellow at 1:1. */
static const unsigned char cga_gray_palette[16] = {
    0, 0, 1, 1, 2, 2, 0, 4, 0, 0, 1, 1, 2, 2, 3, 4
};
