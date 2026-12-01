/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
#ifndef XDIV_SEED_H
#define XDIV_SEED_H
#include <stddef.h>
#define XDIV_SEED_LEN 32
/* fresh seed into a sealed memfd; returns the fd (inheritable) or -errno */
int xdiv_seed_new(void);
/* fixed seed from a file (reference/audit builds only) */
int xdiv_seed_from_file(const char *path);
/* read the seed from XDIV_SEED_FD; 0 if set and read, 1 if unset, -errno on error */
int xdiv_seed_get(unsigned char out[XDIV_SEED_LEN]);
void xdiv_wipe(void *p, size_t n);
#endif
