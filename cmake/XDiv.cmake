# Copyright 2026, Dario Casalinuovo. All rights reserved.
# include(XDiv); xdiv_enable(target)
set(XDIV_BIN "${CMAKE_CURRENT_LIST_DIR}/../build" CACHE PATH "dir of the xdiv binaries")
function(xdiv_enable target)
  target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
  set_property(TARGET ${target} PROPERTY LINKER_LAUNCHER "${XDIV_BIN}/xdiv-ld;--launched")
endfunction()
