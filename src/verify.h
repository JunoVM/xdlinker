/* Copyright 2026, Dario Casalinuovo.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef XDL_VERIFY_H
#define XDL_VERIFY_H
/* 0 when OUT is a permutation of REF (same exported symbols, same section
 * name/size multiset), 1 otherwise, -1 on error; prints PASS/FAIL */
int xdl_verify(const char *ref, const char *out);
#endif
