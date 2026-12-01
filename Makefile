# Copyright 2026, Dario Casalinuovo. All rights reserved.
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror
B = build
COMMON = $(B)/seed.o $(B)/prng.o $(B)/order.o
all: $(B)/xdlinker $(B)/xdlinker-cc $(B)/xdlinker-c++ $(B)/xdlinker-ld
$(B):
	mkdir -p $@
$(B)/%.o: src/%.c src/*.h | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/xdlinker: $(B)/xdlinker.o $(B)/verify.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
$(B)/xdlinker-cc: $(B)/wrap.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
$(B)/xdlinker-c++ $(B)/xdlinker-ld: $(B)/xdlinker-cc
	ln -sf xdlinker-cc $@
$(B)/unit: tests/unit.c src/prng.c src/seed.c src/*.h | $(B)
	$(CC) $(CFLAGS) -o $@ tests/unit.c
unit: $(B)/unit
	$(B)/unit
test: all unit
	$(B)/unit
	sh tests/run.sh
clean:
	rm -rf $(B)
.PHONY: all test clean
