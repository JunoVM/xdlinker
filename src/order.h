/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef XDL_ORDER_H
#define XDL_ORDER_H
#include "prng.h"
enum xdl_linker { XDLINKER_LD_BFD, XDLINKER_LD_LLD, XDLINKER_LD_UNKNOWN };
/* detect the linker the driver will use */
enum xdl_linker xdl_detect_linker(const char *driver, char *const argv[]);
/* shuffle the .text/.data/.rodata/.bss input sections of argv's objects and
 * archives, write the ordering file to fd; returns 0 or -errno */
int xdl_write_order(enum xdl_linker ld, char *const argv[], struct xdl_prng *p, int fd);
#endif
