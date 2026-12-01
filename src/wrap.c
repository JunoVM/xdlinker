/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* xdiv-cc / xdiv-c++ / xdiv-ld, picked by basename(argv[0]).
 * cc/c++: add -ffunction-sections -fdata-sections, exec XDIV_CC/XDIV_CXX.
 * ld: if linking (no -c/-S/-E), write the ordering file to a memfd
 * exposed as /proc/self/fd/N, add the linker option, exec the driver.
 * No XDIV_SEED_FD: exec the real tool unchanged. */
#define _GNU_SOURCE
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
	fprintf(stderr, "xdiv-ld: %s\n", what);
	exit(1);
}

static void run(const char *drv, char **argv)
{
	execvp(drv, argv);
	fprintf(stderr, "xdiv-ld: exec %s: %s\n", drv, strerror(errno));
	exit(1);
}

static const char *envor(const char *name, const char *def)
{
	const char *v = getenv(name);
	return v && *v ? v : def;
}

enum xdiv_linker xdiv_detect_linker(const char *driver, char *const argv[])
{
	for (char *const *a = argv; *a; a++) {
		if (!strncmp(*a, "-fuse-ld=", 9))
			return strstr(*a, "lld") ? XDIV_LD_LLD
				: strstr(*a, "bfd") || !strcmp(*a, "-fuse-ld=ld")
				? XDIV_LD_BFD : XDIV_LD_UNKNOWN;
	}
	char cmd[1024], buf[512];
	snprintf(cmd, sizeof(cmd), "'%s' -print-prog-name=ld 2>/dev/null", driver);
	FILE *f = popen(cmd, "r");
	if (!f)
		return XDIV_LD_UNKNOWN;
	enum xdiv_linker r = XDIV_LD_UNKNOWN;
	if (fgets(buf, sizeof(buf), f))
		r = strstr(buf, "lld") ? XDIV_LD_LLD
			: strstr(buf, "gold") ? XDIV_LD_UNKNOWN : XDIV_LD_BFD;
	pclose(f);
	return r;
}

int main(int argc, char **argv)
{
	char *self = strdup(argv[0]);
	if (!self)
		die("out of memory");
	const char *me = basename(self);
	int isld = !strcmp(me, "xdiv-ld");
	const char *drv;

	if (!isld) {
		drv = !strcmp(me, "xdiv-c++")
			? envor("XDIV_CXX", "c++") : envor("XDIV_CC", "cc");
	} else {
		drv = getenv("XDIV_LD_DRIVER");
		if (!drv || !*drv)
			drv = envor("XDIV_CC", "cc");
		/* as a CMake linker launcher: xdiv-ld --launched DRIVER args... */
		if (argc > 2 && !strcmp(argv[1], "--launched")) {
			drv = argv[2];
			argv += 2;
			argc -= 2;
		}
	}

	char **na = calloc(argc + 4, sizeof(*na));
	if (!na)
		die("out of memory");
	int n = 0;
	na[n++] = (char *)drv;
	if (!isld) {
		na[n++] = "-ffunction-sections";
		na[n++] = "-fdata-sections";
	}
	for (int i = 1; i < argc; i++)
		na[n++] = argv[i];

	unsigned char seed[XDIV_SEED_LEN];
	int r = xdiv_seed_get(seed);
	if (r < 0) {
		fprintf(stderr, "xdiv-ld: seed: %s\n", strerror(-r));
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
			xdiv_wipe(seed, sizeof(seed));
		run(drv, na);
	}

	char *o = strdup(out);
	if (!o)
		die("out of memory");
	struct xdiv_prng *p = xdiv_prng_new(seed, sizeof(seed), basename(o));
	xdiv_wipe(seed, sizeof(seed));
	if (!p)
		die("prng init failed");
	int fd = memfd_create("xdiv-order", 0);
	if (fd < 0)
		die("memfd_create failed");
	enum xdiv_linker ld = xdiv_detect_linker(drv, na);
	r = xdiv_write_order(ld, na, p, fd);
	xdiv_prng_free(p);
	if (r < 0) {
		fprintf(stderr, "xdiv-ld: order: %s\n", strerror(-r));
		return 1;
	}
	char opt[96];
	snprintf(opt, sizeof(opt), "-Wl,--%s-ordering-file=/proc/self/fd/%d",
		ld == XDIV_LD_LLD ? "symbol" : "section", fd);
	na[n] = opt;
	run(drv, na);
	return 1;
}
