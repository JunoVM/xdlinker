/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
#ifndef XDIV_PRNG_H
#define XDIV_PRNG_H
#include <stdint.h>
#include <stddef.h>
struct xdiv_prng;
/* keyed by the seed, separated by a domain string (e.g. output basename) */
struct xdiv_prng *xdiv_prng_new(const unsigned char *seed, size_t seedlen, const char *domain);
uint64_t xdiv_prng_u64(struct xdiv_prng *p);
/* uniform in [0, n) without modulo bias */
uint64_t xdiv_prng_below(struct xdiv_prng *p, uint64_t n);
void xdiv_prng_free(struct xdiv_prng *p);	/* wipes state */
#endif
