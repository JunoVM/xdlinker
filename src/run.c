/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* fork + execvp of an argv array, stdout piped back to the caller. */
#define _GNU_SOURCE
#include "run.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define XDL_MAXRUN 16

static struct {
	FILE *f;
	pid_t pid;
} tab[XDL_MAXRUN];

FILE *xdl_run_open(char *const argv[], enum xdl_err e)
{
	if (!argv || !argv[0])
		return NULL;
	int p[2];
	if (pipe(p) < 0)
		return NULL;
	pid_t pid = fork();
	if (pid < 0) {
		close(p[0]);
		close(p[1]);
		return NULL;
	}
	if (pid == 0) {
		close(p[0]);
		if (dup2(p[1], STDOUT_FILENO) < 0)
			_exit(127);
		close(p[1]);
		if (e == XDL_ERR_DEVNULL) {
			int dn = open("/dev/null", O_WRONLY);
			if (dn >= 0) {
				dup2(dn, STDERR_FILENO);
				close(dn);
			}
		} else if (e == XDL_ERR_MERGE && dup2(STDOUT_FILENO, STDERR_FILENO) < 0) {
			_exit(127);
		}
		execvp(argv[0], argv);
		dprintf(STDERR_FILENO, "xdlinker: exec %s: %s\n", argv[0],
			strerror(errno));
		_exit(127);
	}
	close(p[1]);
	FILE *f = fdopen(p[0], "r");
	if (!f) {
		close(p[0]);
		waitpid(pid, NULL, 0);
		return NULL;
	}
	for (int i = 0; i < XDL_MAXRUN; i++) {
		if (!tab[i].f) {
			tab[i].f = f;
			tab[i].pid = pid;
			return f;
		}
	}
	/* no slot: nobody in the tool ever gets this far */
	fclose(f);
	waitpid(pid, NULL, 0);
	return NULL;
}

int xdl_run_close(FILE *f)
{
	if (!f)
		return -1;
	int i;
	for (i = 0; i < XDL_MAXRUN && tab[i].f != f; i++)
		;
	if (i == XDL_MAXRUN) {
		fclose(f);
		return -1;
	}
	int st = 0;
	while (waitpid(tab[i].pid, &st, 0) < 0 && errno == EINTR)
		;
	tab[i].f = NULL;
	tab[i].pid = 0;
	fclose(f);
	return st;
}

int xdl_run(char *const argv[])
{
	FILE *f = xdl_run_open(argv, XDL_ERR_INHERIT);
	if (!f)
		return 1;
	char buf[4096];
	while (fread(buf, 1, sizeof(buf), f))
		;
	int st = xdl_run_close(f);
	if (st < 0)
		return 1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}
