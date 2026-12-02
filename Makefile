# Copyright 2026, Dario Casalinuovo.
# SPDX-License-Identifier: LGPL-2.1-or-later
CC ?= cc
# x86 only: GCC refuses it for other targets
CF_PROT := $(shell $(CC) -fcf-protection -Werror -c -x c /dev/null -o /dev/null >/dev/null 2>&1 && echo -fcf-protection)
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -D_FORTIFY_SOURCE=2 -fstack-protector-strong -fstack-clash-protection $(CF_PROT) -fPIE
LDFLAGS += -pie -Wl,-z,relro,-z,now,-z,noexecstack
B = build
COMMON = $(B)/seed.o $(B)/prng.o $(B)/order.o $(B)/run.o
all: $(B)/xdlinker $(B)/xdlinker-cc $(B)/xdlinker-c++ $(B)/xdlinker-ld
$(B):
	mkdir -p $@
$(B)/%.o: src/%.c src/*.h | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/xdlinker: $(B)/xdlinker.o $(B)/verify.o $(COMMON)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^
$(B)/xdlinker-cc: $(B)/wrap.o $(COMMON)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^
$(B)/xdlinker-c++ $(B)/xdlinker-ld: $(B)/xdlinker-cc
	ln -sf xdlinker-cc $@
$(B)/unit: tests/unit.c src/prng.c src/seed.c src/*.h | $(B)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tests/unit.c
unit: $(B)/unit
	$(B)/unit
test: all unit
	$(B)/unit
	sh tests/run.sh
	sh tests/metachar.sh
clean:
	rm -rf $(B)
.PHONY: all test clean
