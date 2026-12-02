/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef XDL_PRNG_H
#define XDL_PRNG_H
#include <stdint.h>
#include <stddef.h>
struct xdl_prng;
/* keyed by the seed, separated by a domain string (e.g. output basename) */
struct xdl_prng *xdl_prng_new(const unsigned char *seed, size_t seedlen, const char *domain);
uint64_t xdl_prng_u64(struct xdl_prng *p);
/* uniform in [0, n) without modulo bias */
uint64_t xdl_prng_below(struct xdl_prng *p, uint64_t n);
void xdl_prng_free(struct xdl_prng *p);	/* wipes state */
#endif
