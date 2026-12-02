# Copyright 2026, Dario Casalinuovo.
# SPDX-License-Identifier: LGPL-2.1-or-later
# usage: include this, run make under `xdlinker build -- make`
XDLINKER_BIN ?= $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))/../build
CC := $(XDLINKER_BIN)/xdlinker-cc
CXX := $(XDLINKER_BIN)/xdlinker-c++
LINK.o = $(XDLINKER_BIN)/xdlinker-ld $(LDFLAGS) $(TARGET_ARCH)
LINK.c = $(XDLINKER_BIN)/xdlinker-ld $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) $(TARGET_ARCH)
