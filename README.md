# xdiv

Build-time code-layout diversity for C and C++ that works across build systems. Each build gets a fresh layout: functions and data are placed in a seeded random order, so an exploit tuned against one build does not carry over to another. The exported ABI never changes.

## Contract

- **Ephemeral seed.** `xdiv build -- CMD...` draws 32 bytes from `getrandom(2)`, keeps them in a sealed memfd and passes only the fd number to the build (`XDIV_SEED_FD`). The seed is never written to a file, the environment, argv or a log. When CMD exits the memfd is closed and the in-process copy wiped (`explicit_bzero`). `--seed-file F` (public, fixed seed) exists only for reference and audit builds.
- **Wrappers.** `xdiv-cc` and `xdiv-c++` add `-ffunction-sections -fdata-sections` and then run the real compiler (`XDIV_CC`, `XDIV_CXX`, or `cc` and `c++`). `xdiv-ld` is used as the compiler driver for link steps. It lists the input sections, orders them with a keyed PRNG (key = seed, domain = output basename) and passes the order to the real linker: GNU ld through `--section-ordering-file`, lld through `--symbol-ordering-file`. Without `XDIV_SEED_FD` every wrapper behaves exactly like the plain tool.
- **ABI guard.** Only the order changes. Exported symbols, versions, section contents, struct layout and vtables never do.
- **Checks.** `xdiv build --verify` builds twice with the same seed and compares the results; it fails on any difference. `xdiv verify REF OUT` passes when OUT is a permutation of REF: the same set of sections with the same bytes once relocations are accounted for, and the same exported symbols.
- **Output.** `diversity.json` lists the tool versions and which checks passed. It never contains the seed.
- **Debug info** is kept per build for decoding crashes. It is as sensitive as the binary and is never published.

## Build system adapters

- Make: `include mk/xdiv.mk`, or set `CC=xdiv-cc`.
- CMake: `-DCMAKE_TOOLCHAIN_FILE=cmake/XDivToolchain.cmake`, or `include(XDiv)` and `xdiv_enable(target)`.
- Meson: `--native-file meson/xdiv-native.ini`.

In every case the whole build runs under `xdiv build -- ...`.

## Out of scope for now

- Rust and Go linkers.
- Stack-slot and register-allocation changes, which would need a compiler plugin.
- Install-time relinking.

## Layout

| Path | Role |
|---|---|
| `src/xdiv.c` | `xdiv` subcommands: `build`, `verify` |
| `src/seed.c`, `src/seed.h` | getrandom, sealed memfd, fd handoff, wipe |
| `src/prng.c`, `src/prng.h` | keyed PRNG (ChaCha20 or SipHash-based) |
| `src/wrap.c` | the `xdiv-cc`, `xdiv-c++` and `xdiv-ld` personalities (chosen by argv[0]) |
| `src/order.c`, `src/order.h` | collect the input sections and write the ordering file |
| `src/verify.c` | the permutation check |
| `cmake/` `meson/` `mk/` | build system adapters |
| `tests/` | `run.sh` plus a sample project built with each adapter |
