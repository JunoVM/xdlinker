/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* Unit tests. Includes the sources so the static block function and the
 * memfd helper are reachable. Each case prints PASS/FAIL NAME - detail,
 * then SUMMARY. */
#define _GNU_SOURCE
#include "../src/prng.c"
#include "../src/seed.c"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failed;

static void report(int ok, const char *name, const char *detail)
{
	printf("%s %s - %s\n", ok ? "PASS" : "FAIL", name, detail);
	if (!ok)
		failed++;
}

static void test_chacha20_vector(void)
{
	/* RFC 8439 section 2.3.2: block function, key 00:01:..:1f,
	 * counter 1, nonce 000000090000004a00000000 */
	uint32_t state[16] = {
		0x61707865, 0x3320646e, 0x79622d32, 0x6b206574,
		0x03020100, 0x07060504, 0x0b0a0908, 0x0f0e0d0c,
		0x13121110, 0x17161514, 0x1b1a1918, 0x1f1e1d1c,
		0x00000001, 0x09000000, 0x4a000000, 0x00000000
	};
	uint32_t out[16];
	chacha20_block(out, state);
	static const unsigned char want[64] = {
		0x10, 0xf1, 0xe7, 0xe4, 0xd1, 0x3b, 0x59, 0x15,
		0x50, 0x0f, 0xdd, 0x1f, 0xa3, 0x20, 0x71, 0xc4,
		0xc7, 0xd1, 0xf4, 0xc7, 0x33, 0xc0, 0x68, 0x03,
		0x04, 0x22, 0xaa, 0x9a, 0xc3, 0xd4, 0x6c, 0x4e,
		0xd2, 0x82, 0x64, 0x46, 0x07, 0x9f, 0xaa, 0x09,
		0x14, 0xc2, 0xd7, 0x05, 0xd9, 0x8b, 0x02, 0xa2,
		0xb5, 0x12, 0x9c, 0xd1, 0xde, 0x16, 0x4e, 0xb9,
		0xcb, 0xd0, 0x83, 0xe8, 0xa2, 0x50, 0x3c, 0x4e
	};
	unsigned char got[64];
	for (int i = 0; i < 16; i++) {
		got[4 * i] = (unsigned char)out[i];
		got[4 * i + 1] = (unsigned char)(out[i] >> 8);
		got[4 * i + 2] = (unsigned char)(out[i] >> 16);
		got[4 * i + 3] = (unsigned char)(out[i] >> 24);
	}
	report(memcmp(got, want, 64) == 0, "chacha20-rfc8439-2.3.2",
		"block function matches the RFC test vector");
}

static void fill_seed(unsigned char seed[32])
{
	for (int i = 0; i < 32; i++)
		seed[i] = (unsigned char)(i * 7 + 3);
}

static void test_determinism(void)
{
	unsigned char seed[32];
	fill_seed(seed);
	struct xdl_prng *a = xdl_prng_new(seed, 32, "out.bin");
	struct xdl_prng *b = xdl_prng_new(seed, 32, "out.bin");
	struct xdl_prng *c = xdl_prng_new(seed, 32, "other.bin");
	int same = a && b && c;
	for (int i = 0; i < 100 && same; i++) {
		uint64_t va = xdl_prng_u64(a);
		if (va != xdl_prng_u64(b))
			same = 0;
		if (va == xdl_prng_u64(c))
			same = -1;	/* different domain must differ */
	}
	xdl_prng_free(a);
	xdl_prng_free(b);
	xdl_prng_free(c);
	report(same == 1, "prng-deterministic",
		"same seed+domain gives the same 100 values, other domain differs");
}

static void test_below(void)
{
	unsigned char seed[32];
	fill_seed(seed);
	struct xdl_prng *p = xdl_prng_new(seed, 32, "buckets");
	uint64_t buckets[10] = { 0 };
	for (int i = 0; i < 100000; i++)
		buckets[xdl_prng_below(p, 10)]++;
	int ok = p != NULL;
	for (int i = 0; i < 10 && ok; i++)
		if (buckets[i] < 9000 || buckets[i] > 11000)
			ok = 0;
	xdl_prng_free(p);
	report(ok, "prng-below-uniform",
		"below(10) over 100000 draws: every bucket within 9000..11000");
}

static void test_seed_memfd(void)
{
	int fd = xdl_seed_new();
	char env[16];
	snprintf(env, sizeof(env), "%d", fd);
	setenv("XDLINKER_SEED_FD", env, 1);
	unsigned char got[XDLINKER_SEED_LEN];
	int rc = xdl_seed_get(got);
	unsigned char viafd[XDLINKER_SEED_LEN];
	ssize_t n = pread(fd, viafd, XDLINKER_SEED_LEN, 0);
	int ok = fd >= 0 && rc == 0 && n == XDLINKER_SEED_LEN
		&& memcmp(got, viafd, XDLINKER_SEED_LEN) == 0;
	/* the memfd is sealed: writing must fail with EPERM */
	errno = 0;
	ssize_t w = write(fd, "x", 1);
	report(ok && w < 0 && errno == EPERM, "seed-memfd-sealed",
		"XDLINKER_SEED_FD then seed_get matches pread; write fails with EPERM");
	close(fd);
	unsetenv("XDLINKER_SEED_FD");
}

static void test_seed_unset(void)
{
	unsetenv("XDLINKER_SEED_FD");
	unsigned char got[XDLINKER_SEED_LEN];
	report(xdl_seed_get(got) == 1, "seed-unset",
		"XDLINKER_SEED_FD unset: xdl_seed_get returns 1");
}

static void test_seed_from_file(void)
{
	unsigned char seed[32];
	fill_seed(seed);
	char hex[65];
	for (int i = 0; i < 32; i++)
		snprintf(hex + 2 * i, 3, "%02x", seed[i]);
	FILE *f = fopen("build/seed-hex.tmp", "w");
	if (!f)
		return;
	fwrite(hex, 1, 64, f);
	fclose(f);
	int hfd = xdl_seed_from_file("build/seed-hex.tmp");
	f = fopen("build/seed-raw.tmp", "w");
	if (!f)
		return;
	fwrite(seed, 1, 32, f);
	fclose(f);
	int rfd = xdl_seed_from_file("build/seed-raw.tmp");
	unsigned char a[32], b[32];
	int ok = hfd >= 0 && rfd >= 0
		&& pread(hfd, a, 32, 0) == 32 && pread(rfd, b, 32, 0) == 32
		&& memcmp(a, seed, 32) == 0 && memcmp(b, seed, 32) == 0
		&& xdl_seed_from_file("build/seed-hex.tmp1") == -ENOENT;
	if (hfd >= 0)
		close(hfd);
	if (rfd >= 0)
		close(rfd);
	remove("build/seed-hex.tmp");
	remove("build/seed-raw.tmp");
	report(ok, "seed-from-file",
		"64 hex chars and 32 raw bytes both give the seed; missing file is -ENOENT");
}

int main(void)
{
	test_chacha20_vector();
	test_determinism();
	test_below();
	test_seed_memfd();
	test_seed_unset();
	test_seed_from_file();
	printf("SUMMARY unit: %d failed\n", failed);
	return failed ? 1 : 0;
}
