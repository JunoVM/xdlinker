/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef XDL_SEED_H
#define XDL_SEED_H
#include <stddef.h>
#define XDLINKER_SEED_LEN 32
/* fresh seed into a sealed memfd; returns the fd (inheritable) or -errno */
int xdl_seed_new(void);
/* fixed seed from a file (reference/audit builds only) */
int xdl_seed_from_file(const char *path);
/* read the seed from XDLINKER_SEED_FD; 0 if set and read, 1 if unset, -errno on error */
int xdl_seed_get(unsigned char out[XDLINKER_SEED_LEN]);
void xdl_wipe(void *p, size_t n);
#endif
