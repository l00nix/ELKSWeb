/* SPDX-License-Identifier: GPL-2.0-or-later */
/* CGA mode 4: two interleaved banks, four pixels per byte.
 * Map the browser's RGBI palette to black, cyan, magenta and white. */
static const unsigned char cga_palette[16] = {
    0, 2, 1, 1, 2, 2, 2, 3, 0, 2, 1, 1, 2, 2, 1, 3
};
