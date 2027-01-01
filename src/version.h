/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ELKSWEB_VERSION_H
#define ELKSWEB_VERSION_H
#define EW_VERSION "0.7.5dev14"
#ifdef ELKSWEB_NANOX
#define EW_APP_NAME "WebNX"
#define EW_PACKAGE "webnx"
#define EW_DATA_DIR "/lib/webnx/"
#else
#define EW_APP_NAME "ELKSWeb"
#define EW_PACKAGE "elksweb"
#define EW_DATA_DIR "/lib/web/"
#endif
#endif
