/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
/* xdlinker-cc / xdlinker-c++ / xdlinker-ld, picked by basename(argv[0]).
 * cc/c++: add -ffunction-sections -fdata-sections, exec XDLINKER_CC/XDLINKER_CXX.
 * ld: if linking (no -c/-S/-E), write the ordering file to a memfd
 * exposed as /proc/self/fd/N, add the linker option, exec the driver.
 * No XDLINKER_SEED_FD: exec the real tool unchanged. */
#define _GNU_SOURCE
#include "run.h"
#include "seed.h"
#include "prng.h"
#include "order.h"

#include <errno.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static void die(const char *what)
{
	fprintf(stderr, "xdlinker-ld: %s\n", what);
	exit(1);
}

static void run(const char *drv, char **argv)
{
	execvp(drv, argv);
	fprintf(stderr, "xdlinker-ld: exec %s: %s\n", drv, strerror(errno));
	exit(1);
}

static const char *envor(const char *name, const char *def)
{
	const char *v = getenv(name);
	return v && *v ? v : def;
}

enum xdl_linker xdl_detect_linker(const char *driver, char *const argv[])
{
	for (char *const *a = argv; *a; a++) {
		if (!strncmp(*a, "-fuse-ld=", 9))
			return strstr(*a, "lld") ? XDLINKER_LD_LLD
				: strstr(*a, "bfd") || !strcmp(*a, "-fuse-ld=ld")
				? XDLINKER_LD_BFD : XDLINKER_LD_UNKNOWN;
	}
	char buf[512];
	char *av[] = { (char *)driver, "-print-prog-name=ld", NULL };
	FILE *f = xdl_run_open(av, XDL_ERR_DEVNULL);
	if (!f)
		return XDLINKER_LD_UNKNOWN;
	enum xdl_linker r = XDLINKER_LD_UNKNOWN;
	if (fgets(buf, sizeof(buf), f))
		r = strstr(buf, "lld") ? XDLINKER_LD_LLD
			: strstr(buf, "gold") ? XDLINKER_LD_UNKNOWN : XDLINKER_LD_BFD;
	xdl_run_close(f);
	return r;
}

int main(int argc, char **argv)
{
	char *self = strdup(argv[0]);
	if (!self)
		die("out of memory");
	const char *me = basename(self);
	int isld = !strcmp(me, "xdlinker-ld");
	const char *drv;
	int launched = 0;

	if (!isld) {
		drv = !strcmp(me, "xdlinker-c++")
			? envor("XDLINKER_CXX", "c++") : envor("XDLINKER_CC", "cc");
	} else {
		drv = getenv("XDLINKER_LD_DRIVER");
		if (!drv || !*drv)
			drv = envor("XDLINKER_CC", "cc");
		/* as a CMake linker launcher: xdlinker-ld --launched DRIVER args... */
		if (argc > 2 && !strcmp(argv[1], "--launched")) {
			drv = argv[2];
			argv += 2;
			argc -= 2;
			launched = 1;
		}
	}

	char *dbuf = NULL;
	char *dws[16] = {0};
	int ndw = 0;
	if (!launched && strpbrk(drv, " \t")) {
		dbuf = strdup(drv);
		if (!dbuf)
			die("out of memory");
		for (char *w = strtok(dbuf, " \t"); w; w = strtok(NULL, " \t")) {
			if (ndw >= 16)
				die("driver has too many words");
			dws[ndw++] = w;
		}
		if (ndw)
			drv = dws[0];
	}

	char **na = calloc(argc + 4 + (ndw ? ndw - 1 : 0), sizeof(*na));
	if (!na)
		die("out of memory");
	int n = 0;
	na[n++] = (char *)drv;
	for (int i = 1; i < ndw; i++)
		na[n++] = dws[i];
	if (!isld) {
		na[n++] = "-ffunction-sections";
		na[n++] = "-fdata-sections";
	}
	for (int i = 1; i < argc; i++)
		na[n++] = argv[i];

	unsigned char seed[XDLINKER_SEED_LEN];
	int r = xdl_seed_get(seed);
	if (r < 0) {
		fprintf(stderr, "xdlinker-ld: seed: %s\n", strerror(-r));
		return 1;
	}
	int compile = 0;
	const char *out = "a.out";
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-c") || !strcmp(argv[i], "-S")
				|| !strcmp(argv[i], "-E"))
			compile = 1;
		else if (!strcmp(argv[i], "-o") && i + 1 < argc)
			out = argv[++i];
		else if (!strncmp(argv[i], "-o", 2) && argv[i][2])
			out = argv[i] + 2;
	}
	if (r == 1 || compile) {
		if (r == 0)
			xdl_wipe(seed, sizeof(seed));
		run(drv, na);
	}

	char *o = strdup(out);
	if (!o)
		die("out of memory");
	struct xdl_prng *p = xdl_prng_new(seed, sizeof(seed), basename(o));
	xdl_wipe(seed, sizeof(seed));
	if (!p)
		die("prng init failed");
	int fd = memfd_create("xdlinker-order", 0);
	if (fd < 0)
		die("memfd_create failed");
	enum xdl_linker ld = xdl_detect_linker(drv, na);
	r = xdl_write_order(ld, na, p, fd);
	xdl_prng_free(p);
	if (r < 0) {
		fprintf(stderr, "xdlinker-ld: order: %s\n", strerror(-r));
		return 1;
	}
	char opt[96];
	snprintf(opt, sizeof(opt), "-Wl,--%s-ordering-file=/proc/self/fd/%d",
		ld == XDLINKER_LD_LLD ? "symbol" : "section", fd);
	na[n] = opt;
	run(drv, na);
	return 1;
}
