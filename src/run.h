/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* Run an argv array with fork + execvp: no shell, so no word splitting of
 * the arguments and no metacharacter evaluation. Every caller that used to
 * reach system()/popen() goes through this instead.
 * xdl_run_open() hands back the child's stdout as a FILE * that the caller
 * must drain and then pass to xdl_run_close(). Nothing in the tool runs more
 * than a couple of commands at a time, so the pid table stays small. */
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
