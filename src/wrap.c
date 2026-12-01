/* Copyright 2026, Dario Casalinuovo. All rights reserved. */
/* xdiv-cc / xdiv-c++ / xdiv-ld, picked by basename(argv[0]).
 * cc/c++: add -ffunction-sections -fdata-sections, exec XDIV_CC/XDIV_CXX.
 * ld: if linking (no -c/-S/-E), write the ordering file to a private
 * O_TMPFILE or memfd exposed as /proc/self/fd/N, add the linker option, exec the driver.
 * No XDIV_SEED_FD: exec the real tool unchanged. */
#include "seed.h"
#include "prng.h"
#include "order.h"

int main(int argc, char **argv)
{
	(void)argc; (void)argv;
	return 2;	/* TODO */
}
