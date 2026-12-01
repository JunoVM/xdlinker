# Copyright 2026, Dario Casalinuovo. All rights reserved.
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror
B = build
COMMON = $(B)/seed.o $(B)/prng.o $(B)/order.o
all: $(B)/xdiv $(B)/xdiv-cc $(B)/xdiv-c++ $(B)/xdiv-ld
$(B):
	mkdir -p $@
$(B)/%.o: src/%.c src/*.h | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/xdiv: $(B)/xdiv.o $(B)/verify.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
$(B)/xdiv-cc: $(B)/wrap.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
$(B)/xdiv-c++ $(B)/xdiv-ld: $(B)/xdiv-cc
	ln -sf xdiv-cc $@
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
