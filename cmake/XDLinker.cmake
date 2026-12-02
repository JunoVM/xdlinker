# Copyright 2026, Dario Casalinuovo.
# SPDX-License-Identifier: LGPL-2.1-or-later
# include(XDLinker); xdlinker_enable(target)
set(XDLINKER_BIN "${CMAKE_CURRENT_LIST_DIR}/../build" CACHE PATH "dir of the xdlinker binaries")
function(xdlinker_enable target)
  target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
  set_property(TARGET ${target} PROPERTY LINKER_LAUNCHER "${XDLINKER_BIN}/xdlinker-ld;--launched")
endfunction()
