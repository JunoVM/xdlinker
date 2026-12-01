# Copyright 2026, Dario Casalinuovo. All rights reserved.
# usage: include this, run make under `xdiv build -- make`
XDIV_BIN ?= $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))/../build
CC := $(XDIV_BIN)/xdiv-cc
CXX := $(XDIV_BIN)/xdiv-c++
LINK.o = $(XDIV_BIN)/xdiv-ld $(LDFLAGS) $(TARGET_ARCH)
LINK.c = $(XDIV_BIN)/xdiv-ld $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH)
