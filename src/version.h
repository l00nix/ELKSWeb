/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ELKSWEB_VERSION_H
#define ELKSWEB_VERSION_H
#define EW_VERSION "0.7.5dev16"
#ifdef ELKSWEB_NANOX
#define EW_APP_NAME "WebNX"
#define EW_PACKAGE "webnx"
#define EW_DEVICE "webnx"
#else
#define EW_APP_NAME "ELKSWeb"
#define EW_PACKAGE "elksweb"
#define EW_DEVICE "web"
#endif
#define EW_DATA_DIR "/lib/" EW_DEVICE "/"
#ifndef EW_HOME_URL
#define EW_HOME_URL "http://elksweb.8088retro.com/" EW_DEVICE "/"
#endif
#endif
