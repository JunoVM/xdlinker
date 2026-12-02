/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include "run.h"
#include "verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cmpstr(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

/* collect the output of an already running command, sorted; NULL on failure
 * is decided by the caller from the child's exit status */
static char **lines(FILE *f, int objdump, size_t *n)
{
	char **v = NULL, buf[4096];
	size_t cnt = 0, cap = 0;
	*n = 0;
	while (fgets(buf, sizeof(buf), f)) {
		char *s = buf, *e = buf + strlen(buf);
		while (e > s && (e[-1] == '\n' || e[-1] == '\r'))
			*--e = 0;
		char key[4200];
		if (objdump == 2) {
			/* nm -S: "addr size type name" or "addr type name" */
			char a[64], b[64], c[64], name[1024];
			int k = sscanf(s, "%63s %63s %63s %1023s", a, b, c, name);
			if (k == 4)
				snprintf(key, sizeof(key), "%s %s %s", name, c, b);
			else if (k == 3)
				snprintf(key, sizeof(key), "%s %s -", c, b);
			else
				continue;
			s = key;
		} else if (objdump) {
			/* "  idx name size ..." section rows */
			int idx;
			char name[512], size[32], v[32], l[32], off[32], al[32];
			if (sscanf(s, " %d %511s %31s %31s %31s %31s %31s", &idx, name,
					size, v, l, off, al) != 7)
				continue;
			snprintf(key, sizeof(key), "%s %s %s", name, al, size);
			s = key;
		} else {
			/* "addr type name": keep name (strip @version noise kept) */
			char *last = strrchr(s, ' ');
			if (!last)
				continue;
			s = last + 1;
		}
		if (cnt == cap) {
			cap = cap ? cap * 2 : 64;
			v = realloc(v, cap * sizeof(*v));
			if (!v)
				exit(1);
		}
		v[cnt++] = strdup(s);
	}
	if (v)
		qsort(v, cnt, sizeof(*v), cmpstr);
	*n = cnt;
	return v;
}

/* symbols in the file: a reorder adds at most one alignment gap per symbol */
static size_t nsyms;

/* sections: "name 2**align size" rows; every symbol already kept its size,
 * so a size may differ only by the padding a reorder can introduce */
static int rowcmp(const char *x, const char *y, int tol)
{
	if (!tol)
		return strcmp(x, y);
	const char *p = strstr(x, " 2**");
	long slack = p ? (1L << atoi(p + 4)) * (long)nsyms : 0;
	const char *sx = strrchr(x, ' '), *sy = strrchr(y, ' ');
	if (!sx || !sy || sx - x != sy - y || strncmp(x, y, sx - x))
		return 1;
	long a = strtol(sx + 1, NULL, 16), b = strtol(sy + 1, NULL, 16);
	return (a > b ? a - b : b - a) > slack;
}

static int same(char **a, size_t na, char **b, size_t nb, const char **diff,
	int tol)
{
	size_t i;
	for (i = 0; i < na && i < nb; i++)
		if (rowcmp(a[i], b[i], tol))
			break;
	if (i == na && i == nb)
		return 1;
	*diff = i < na ? a[i] : b[i];
	return 0;
}

static void freev(char **v, size_t n)
{
	for (size_t i = 0; i < n; i++)
		free(v[i]);
	free(v);
}

/* run "tool path" with no shell: the tool string is split on spaces only and
 * the path is handed to execvp as one argument, whatever it contains */
static char **runtool(const char *tool, const char *path, int objdump,
	size_t *n)
{
	size_t slots = 3;
	for (const char *p = tool; *p; p++)
		if (*p == ' ')
			slots++;
	char **av = calloc(slots, sizeof(*av)), *dup = strdup(tool);
	if (!av || !dup) {
		free(av);
		free(dup);
		return NULL;
	}
	int i = 0;
	for (char *w = strtok(dup, " "); w; w = strtok(NULL, " "))
		av[i++] = w;
	av[i++] = (char *)path;
	av[i] = NULL;

	char **v = NULL;
	FILE *f = xdl_run_open(av, XDL_ERR_DEVNULL);
	if (f) {
		v = lines(f, objdump, n);
		int st = xdl_run_close(f);
		if (st != 0) {
			if (v)
				freev(v, *n);
			v = NULL;
			*n = 0;
		}
	}
	free(av);
	free(dup);
	return v;
}

static char **run2(const char *tool, const char *fallback, const char *path,
	int objdump, size_t *n)
{
	char **v = runtool(tool, path, objdump, n);
	if (!v && fallback)
		v = runtool(fallback, path, objdump, n);
	return v;
}

static int compare(const char *what, const char *tool, const char *fb,
	const char *ref, const char *out, int objdump)
{
	size_t na, nb;
	char **a = run2(tool, fb, ref, objdump, &na);
	char **b = run2(tool, fb, out, objdump, &nb);
	const char *d = NULL;
	int ok = -1;
	if (objdump == 2 && a)
		nsyms = na;
	if (a && b)
		ok = same(a, na, b, nb, &d, objdump == 1);
	if (ok == 0)
		printf("FAIL verify - %s differ (first: %s)\n", what, d);
	else if (ok < 0)
		printf("FAIL verify - cannot read %s\n", what);
	if (a)
		freev(a, na);
	if (b)
		freev(b, nb);
	return ok == 1;
}

int xdl_verify(const char *ref, const char *out)
{
	if (!compare("exported symbols", "nm -D --defined-only",
			"nm --defined-only", ref, out, 0))
		return 1;
	/* every symbol keeps its own size and type: a reorder moves symbols but
	 * never resizes one, so only the padding between them may change */
	if (!compare("symbol sizes", "nm -S --defined-only",
			"nm -D -S --defined-only", ref, out, 2))
		return 1;
	if (!compare("sections", "objdump -h", NULL, ref, out, 1))
		return 1;
	printf("PASS verify - same symbols, symbol sizes and sections\n");
	return 0;
}
