/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
#ifndef XDIV_VERIFY_H
#define XDIV_VERIFY_H
/* 0 when OUT is a permutation of REF (same exported symbols, same section
 * name/size multiset), 1 otherwise, -1 on error; prints PASS/FAIL */
int xdiv_verify(const char *ref, const char *out);
#endif
