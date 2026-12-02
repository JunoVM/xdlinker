/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
/* fork + execvp of an argv array: no shell, no word splitting.
 * The pid table is small, the tool runs only a few commands at a time. */
#ifndef XDL_RUN_H
#define XDL_RUN_H

#include <stdio.h>

/* what to do with the child's stderr */
enum xdl_err {
	XDL_ERR_INHERIT,	/* leave it alone */
	XDL_ERR_DEVNULL,	/* the old "2>/dev/null" */
	XDL_ERR_MERGE		/* the old "2>&1" */
};

/* returns the child's stdout, or NULL if fork/pipe/exec bookkeeping failed */
FILE *xdl_run_open(char *const argv[], enum xdl_err e);
/* drain the pipe first: waits for the child and returns its wait status,
 * like pclose() */
int xdl_run_close(FILE *f);
/* convenience for commands whose output nobody reads: discard stdout,
 * wait, and return the child's exit code (128 + signal on a signal) */
int xdl_run(char *const argv[]);

#endif
