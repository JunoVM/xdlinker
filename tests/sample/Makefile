# Copyright 2026, Dario Casalinuovo.
# SPDX-License-Identifier: LGPL-2.1-or-later
include $(dir $(lastword $(MAKEFILE_LIST)))../../mk/xdlinker.mk
OUT ?= out
all: $(OUT)/sample $(OUT)/libsample.so
$(OUT):
	mkdir -p $@
$(OUT)/lib.o: lib.c lib.h | $(OUT)
	$(CC) -fPIC -c -o $@ lib.c
$(OUT)/main.o: main.c lib.h | $(OUT)
	$(CC) -c -o $@ main.c
$(OUT)/libsample.so: $(OUT)/lib.o
	$(XDLINKER_BIN)/xdlinker-ld -shared -o $@ $<
$(OUT)/sample: $(OUT)/main.o $(OUT)/libsample.so
	$(XDLINKER_BIN)/xdlinker-ld -o $@ $(OUT)/main.o -L$(OUT) -lsample -Wl,-rpath,'$$ORIGIN'
clean:
	rm -rf $(OUT)
.PHONY: all clean
