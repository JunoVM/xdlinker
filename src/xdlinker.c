/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* xdlinker build [--verify] [--seed-file F] [--out DIR] -- CMD...   run CMD with XDLINKER_SEED_FD set
 * xdlinker verify REF OUT                               permutation check
 * xdlinker version */
#define _GNU_SOURCE
#include "seed.h"
#include "verify.h"

#include <dirent.h>
#include <stdarg.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int runcmd(char **cmd)
{
	pid_t pid = fork();
	if (pid < 0) {
		perror("xdlinker: fork");
		return 1;
	}
	if (pid == 0) {
		execvp(cmd[0], cmd);
		fprintf(stderr, "xdlinker: exec %s: %s\n", cmd[0], strerror(errno));
		_exit(127);
	}
	int st;
	if (waitpid(pid, &st, 0) < 0)
		return 1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

static int sh(const char *fmt, ...)
{
	char c[8192];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(c, sizeof(c), fmt, ap);
	va_end(ap);
	return system(c);
}

static int filecmp(const char *a, const char *b)
{
	FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
	int diff = 0;
	if (!fa || !fb)
		diff = 1;
	else {
		int x, y;
		do {
			x = fgetc(fa);
			y = fgetc(fb);
			if (x != y) {
				diff = 1;
				break;
			}
		} while (x != EOF);
	}
	if (fa)
		fclose(fa);
	if (fb)
		fclose(fb);
	return diff;
}

/* first differing path under a (relative to b), or 0 */
static int treecmp(const char *a, const char *b)
{
	DIR *d = opendir(a);
	if (!d)
		return 1;
	struct dirent *e;
	int diff = 0;
	while (!diff && (e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		char pa[4096], pb[4096];
		snprintf(pa, sizeof(pa), "%s/%s", a, e->d_name);
		snprintf(pb, sizeof(pb), "%s/%s", b, e->d_name);
		struct stat st;
		if (lstat(pa, &st) < 0)
			continue;
		if (S_ISDIR(st.st_mode))
			diff = treecmp(pa, pb);
		else if (S_ISREG(st.st_mode) && filecmp(pa, pb)) {
			printf("xdlinker: differs: %s\n", pa);
			diff = 1;
		}
	}
	closedir(d);
	return diff;
}

static void first_line(const char *cmd, char *out, size_t n)
{
	out[0] = 0;
	FILE *f = popen(cmd, "r");
	if (!f)
		return;
	if (fgets(out, (int)n, f))
		out[strcspn(out, "\n")] = 0;
	pclose(f);
	for (char *p = out; *p; p++)
		if (*p == '"' || *p == '\\')
			*p = ' ';
}

static void write_json(const char *dir, const char *verify)
{
	char cc[512], ld[512], cmd[600], path[4096];
	const char *c = getenv("XDLINKER_CC");
	snprintf(cmd, sizeof(cmd), "%s --version 2>&1", c && *c ? c : "cc");
	first_line(cmd, cc, sizeof(cc));
	first_line("ld --version 2>&1", ld, sizeof(ld));
	snprintf(path, sizeof(path), "%s/diversity.json", dir);
	FILE *f = fopen(path, "w");
	if (!f) {
		perror("xdlinker: diversity.json");
		return;
	}
	fprintf(f, "{\"xdlinker\":\"0.1\",\"cc\":\"%s\",\"ld\":\"%s\",\"verify\":%s}\n",
		cc, ld, verify);
	fclose(f);
}

static int cmd_build(int argc, char **argv)
{
	int verify = 0, i;
	const char *seedfile = NULL, *out = NULL;
	for (i = 2; i < argc && strcmp(argv[i], "--"); i++) {
		if (!strcmp(argv[i], "--verify"))
			verify = 1;
		else if (!strcmp(argv[i], "--seed-file") && i + 1 < argc)
			seedfile = argv[++i];
		else if (!strcmp(argv[i], "--out") && i + 1 < argc)
			out = argv[++i];
		else {
			fprintf(stderr, "xdlinker: bad option %s\n", argv[i]);
			return 2;
		}
	}
	if (i >= argc - 1) {
		fprintf(stderr, "xdlinker: build needs -- CMD...\n");
		return 2;
	}
	if (verify && !out) {
		fprintf(stderr, "xdlinker: --verify needs --out DIR\n");
		return 2;
	}
	char **cmd = argv + i + 1;
	int fd = seedfile ? xdl_seed_from_file(seedfile) : xdl_seed_new();
	if (fd < 0) {
		fprintf(stderr, "xdlinker: seed: %s\n", strerror(-fd));
		return 1;
	}
	char num[16];
	snprintf(num, sizeof(num), "%d", fd);
	setenv("XDLINKER_SEED_FD", num, 1);
	int rc = runcmd(cmd);
	const char *vstr = "null";
	if (verify && rc == 0) {
		char ref[4200];
		snprintf(ref, sizeof(ref), "%s.xdlinker-ref", out);
		sh("rm -rf '%s'; cp -a '%s' '%s'", ref, out, ref);
		rc = runcmd(cmd);
		if (rc == 0) {
			if (treecmp(out, ref)) {
				fprintf(stderr, "xdlinker: verify failed\n");
				rc = 1;
				vstr = "false";
			} else {
				vstr = "true";
				sh("rm -rf '%s'", ref);
			}
		}
	}
	close(fd);
	if (out && rc == 0)
		write_json(out, vstr);
	return rc;
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: xdlinker build|verify|version\n");
		return 2;
	}
	if (!strcmp(argv[1], "version")) {
		puts("0.1");
		return 0;
	}
	if (!strcmp(argv[1], "verify")) {
		if (argc != 4) {
			fprintf(stderr, "usage: xdlinker verify REF OUT\n");
			return 2;
		}
		return xdl_verify(argv[2], argv[3]) ? 1 : 0;
	}
	if (!strcmp(argv[1], "build"))
		return cmd_build(argc, argv);
	fprintf(stderr, "xdlinker: unknown command %s\n", argv[1]);
	return 2;
}
