/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
/* Keyed PRNG: ChaCha20 block function (RFC 8439), key = seed, nonce from
 * two FNV-1a-64 hashes of the domain string. */
#include "seed.h"
#include "prng.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FNV_OFFSET 0xcbf29ce484222325ULL
#define FNV_PRIME 0x00000100000001b3ULL

static uint64_t fnv1a64(const char *s, size_t len)
{
	uint64_t h = FNV_OFFSET;
	for (size_t i = 0; i < len; i++) {
		h ^= (unsigned char)s[i];
		h *= FNV_PRIME;
	}
	return h;
}

/* nonce = LE(h1) || first 4 bytes LE(h2), 12 bytes total */
static void prng_nonce(const char *domain, unsigned char out[12])
{
	size_t len = strlen(domain);
	uint64_t h1 = fnv1a64(domain, len);
	uint64_t h2 = fnv1a64(domain, len);	/* of domain + "\x01" */
	h2 ^= (unsigned char)1;
	h2 *= FNV_PRIME;
	for (int i = 0; i < 8; i++)
		out[i] = (unsigned char)(h1 >> (8 * i));
	for (int i = 0; i < 4; i++)
		out[8 + i] = (unsigned char)(h2 >> (8 * i));
}

static void chacha20_block(uint32_t out[16], const uint32_t in[16])
{
	uint32_t x[16];
	memcpy(x, in, sizeof(x));
#define ROTL(v, c) (((v) << (c)) | ((v) >> (32 - (c))))
#define QR(a, b, c, d) do { \
		x[a] += x[b]; x[d] = ROTL(x[d] ^ x[a], 16); \
		x[c] += x[d]; x[b] = ROTL(x[b] ^ x[c], 12); \
		x[a] += x[b]; x[d] = ROTL(x[d] ^ x[a], 8); \
		x[c] += x[d]; x[b] = ROTL(x[b] ^ x[c], 7); \
	} while (0)
	for (int i = 0; i < 10; i++) {
		QR(0, 4, 8, 12); QR(1, 5, 9, 13); QR(2, 6, 10, 14); QR(3, 7, 11, 15);
		QR(0, 5, 10, 15); QR(1, 6, 11, 12); QR(2, 7, 8, 13); QR(3, 4, 9, 14);
	}
#undef QR
#undef ROTL
	for (int i = 0; i < 16; i++)
		out[i] = x[i] + in[i];
}

struct xdl_prng {
	uint32_t state[16];		/* 12 = counter, 13..15 = nonce */
	unsigned char buf[64];
	size_t off;				/* next keystream byte */
};

struct xdl_prng *xdl_prng_new(const unsigned char *seed, size_t seedlen,
		const char *domain)
{
	if (!seed || seedlen < 32 || !domain)
		return NULL;
	struct xdl_prng *p = calloc(1, sizeof(*p));
	if (!p)
		return NULL;
	static const uint32_t sigma[4] = { 0x61707865, 0x3320646e,
		0x79622d32, 0x6b206574 };
	memcpy(p->state, sigma, sizeof(sigma));
	for (int i = 0; i < 8; i++)
		p->state[4 + i] = (uint32_t)seed[4 * i]
			| ((uint32_t)seed[4 * i + 1] << 8)
			| ((uint32_t)seed[4 * i + 2] << 16)
			| ((uint32_t)seed[4 * i + 3] << 24);
	p->state[12] = 0;		/* counter */
	unsigned char nonce[12];
	prng_nonce(domain, nonce);
	for (int i = 0; i < 3; i++)
		p->state[13 + i] = (uint32_t)nonce[4 * i]
			| ((uint32_t)nonce[4 * i + 1] << 8)
			| ((uint32_t)nonce[4 * i + 2] << 16)
			| ((uint32_t)nonce[4 * i + 3] << 24);
	explicit_bzero(nonce, sizeof(nonce));
	p->off = sizeof(p->buf);	/* refill on first draw */
	return p;
}

uint64_t xdl_prng_u64(struct xdl_prng *p)
{
	if (p->off + 8 > sizeof(p->buf)) {
		uint32_t out[16];
		chacha20_block(out, p->state);
		p->state[12]++;		/* 2^96 blocks: no wraparound concern */
		for (int i = 0; i < 16; i++) {
			p->buf[4 * i] = (unsigned char)out[i];
			p->buf[4 * i + 1] = (unsigned char)(out[i] >> 8);
			p->buf[4 * i + 2] = (unsigned char)(out[i] >> 16);
			p->buf[4 * i + 3] = (unsigned char)(out[i] >> 24);
		}
		explicit_bzero(out, sizeof(out));
		p->off = 0;
	}
	uint64_t v = 0;
	for (int i = 7; i >= 0; i--)
		v = (v << 8) | p->buf[p->off + i];
	p->off += 8;
	return v;
}

uint64_t xdl_prng_below(struct xdl_prng *p, uint64_t n)
{
	if (n == 0)
		return 0;
	uint64_t lim = UINT64_MAX - UINT64_MAX % n;
	uint64_t v;
	do {
		v = xdl_prng_u64(p);
	} while (v >= lim);
	return v % n;
}

void xdl_prng_free(struct xdl_prng *p)
{
	if (!p)
		return;
	explicit_bzero(p, sizeof(*p));
	free(p);
}
