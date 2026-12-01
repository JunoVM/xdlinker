/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
#ifndef XDIV_ORDER_H
#define XDIV_ORDER_H
#include "prng.h"
enum xdiv_linker { XDIV_LD_BFD, XDIV_LD_LLD, XDIV_LD_UNKNOWN };
/* detect the linker the driver will use */
enum xdiv_linker xdiv_detect_linker(const char *driver, char *const argv[]);
/* list .text.* / .data.* / .rodata.* / .bss.* input sections of the objects
 * and archives in argv, shuffle within each output section kind, write the
 * ordering file in the linker's syntax to fd; returns 0 or -errno */
int xdiv_write_order(enum xdiv_linker ld, char *const argv[], struct xdiv_prng *p, int fd);
#endif
