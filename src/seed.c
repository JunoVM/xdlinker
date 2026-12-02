/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
/* Seed handling: getrandom into a sealed memfd, fd handoff via XDLINKER_SEED_FD. */
#define _GNU_SOURCE
#include "seed.h"
#include "prng.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <unistd.h>

static int hexval(unsigned char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static int xdl_seed_to_memfd(const unsigned char buf[XDLINKER_SEED_LEN])
{
	/* MFD_ALLOW_SEALING, without MFD_CLOEXEC: the fd is passed to exec */
	int fd = memfd_create("xdlinker-seed", MFD_ALLOW_SEALING);
	if (fd < 0)
		return -errno;
	ssize_t n = write(fd, buf, XDLINKER_SEED_LEN);
	explicit_bzero((void *)buf, XDLINKER_SEED_LEN);
	if (n != XDLINKER_SEED_LEN) {
		int e = errno;
		close(fd);
		return n < 0 ? -(int)e : -EIO;
	}
	if (lseek(fd, 0, SEEK_SET) < 0) {
		int e = errno;
		close(fd);
		return -(int)e;
	}
	unsigned seals = F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE;
	if (fcntl(fd, F_ADD_SEALS, seals) < 0) {
		int e = errno;
		close(fd);
		return -(int)e;
	}
	return fd;
}

int xdl_seed_new(void)
{
	unsigned char buf[XDLINKER_SEED_LEN];
	size_t got = 0;
	while (got < XDLINKER_SEED_LEN) {
		ssize_t n = getrandom(buf + got, XDLINKER_SEED_LEN - got, 0);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -errno;
		}
		got += (size_t)n;
	}
	return xdl_seed_to_memfd(buf);
}

int xdl_seed_from_file(const char *path)
{
	int in = open(path, O_RDONLY);
	if (in < 0)
		return -errno;
	unsigned char buf[2 * XDLINKER_SEED_LEN];
	explicit_bzero(buf, sizeof(buf));
	size_t got = 0;
	while (got < sizeof(buf)) {
		ssize_t n = read(in, buf + got, sizeof(buf) - got);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			int e = errno;
			close(in);
			explicit_bzero(buf, sizeof(buf));
			return -(int)e;
		}
		if (n == 0)
			break;
		got += (size_t)n;
	}
	close(in);
	unsigned char seed[XDLINKER_SEED_LEN];
	if (got == 2 * XDLINKER_SEED_LEN) {
		/* 64 hex chars: decode */
		for (int i = 0; i < XDLINKER_SEED_LEN; i++) {
			int hi = hexval(buf[2 * i]);
			int lo = hexval(buf[2 * i + 1]);
			if (hi < 0 || lo < 0) {
				explicit_bzero(buf, sizeof(buf));
				return -EINVAL;
			}
			seed[i] = (unsigned char)(hi << 4 | lo);
		}
	} else if (got >= XDLINKER_SEED_LEN) {
		memcpy(seed, buf, XDLINKER_SEED_LEN);
	} else {
		explicit_bzero(buf, sizeof(buf));
		return -ENODATA;	/* too short */
	}
	explicit_bzero(buf, sizeof(buf));
	return xdl_seed_to_memfd(seed);
}

int xdl_seed_get(unsigned char out[XDLINKER_SEED_LEN])
{
	const char *s = getenv("XDLINKER_SEED_FD");
	if (!s || !*s)
		return 1;
	char *end = NULL;
	long fd = strtol(s, &end, 10);
	if (!end || *end != '\0' || fd < 0 || fd > 1024 * 1024)
		return -EINVAL;
	size_t got = 0;
	while (got < XDLINKER_SEED_LEN) {
		ssize_t n = pread((int)fd, out + got, XDLINKER_SEED_LEN - got, (off_t)got);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -errno;
		}
		if (n == 0)
			return -ENODATA;
		got += (size_t)n;
	}
	return 0;
}

void xdl_wipe(void *p, size_t n)
{
	explicit_bzero(p, n);
}
