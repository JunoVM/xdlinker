# xdlinker

Build-time code-layout diversity for C and C++ that works across build systems. Each build gets a fresh layout: functions and data are placed in a seeded random order, so an exploit tuned against one build does not carry over to another. The exported ABI never changes.

## Quick start

    make && make test
    build/xdlinker build -- make CC=$PWD/build/xdlinker-cc

Every build gets a different layout, and `diversity.json` says which checks passed. To see it work on a real project, build twice and compare: the binaries differ, `xdlinker verify` accepts the pair, and the exported symbols are identical. juno does exactly this with `make diverse`.

## Install

    make
    cp -a build/xdlinker build/xdlinker-cc build/xdlinker-c++ build/xdlinker-ld ~/.local/bin/

There's no install target yet. `make` builds `xdlinker` and its wrappers in `build/`; `xdlinker-c++` and `xdlinker-ld` are links to `xdlinker-cc`, which picks its role from the name it was called by, so copy them with `cp -a` to keep the links. The build system adapters (`mk/`, `cmake/`, `meson/`) are used from the checkout.

## Contract

- **Ephemeral seed.** `xdlinker build -- CMD...` draws 32 bytes from `getrandom(2)`, keeps them in a sealed memfd and passes only the fd number to the build (`XDLINKER_SEED_FD`). The seed is never written to a file, the environment, argv or a log. When CMD exits the memfd is closed and the in-process copy wiped (`explicit_bzero`). `--seed-file F` (public, fixed seed) exists only for reference and audit builds.
- **Wrappers.** `xdlinker-cc` and `xdlinker-c++` add `-ffunction-sections -fdata-sections` and then run the real compiler (`XDLINKER_CC`, `XDLINKER_CXX`, or `cc` and `c++`). `xdlinker-ld` is used as the compiler driver for link steps. It lists the input sections, orders them with a keyed PRNG (key = seed, domain = output basename) and passes the order to the real linker: GNU ld through `--section-ordering-file`, lld through `--symbol-ordering-file`. Without `XDLINKER_SEED_FD` every wrapper behaves exactly like the plain tool.
- **ABI guard.** Only the order changes. Exported symbols, versions, section contents, struct layout and vtables never do.
- **Checks.** `xdlinker build --verify` builds twice with the same seed and compares the results; it fails on any difference. `xdlinker verify REF OUT` passes when OUT is a permutation of REF: the same set of sections with the same bytes once relocations are accounted for, and the same exported symbols.
- **Output.** `diversity.json` lists the tool versions and which checks passed. It never contains the seed.
- **Debug info** is kept per build for decoding crashes. It is as sensitive as the binary and is never published.

## Build system adapters

- Make: `include mk/xdlinker.mk`, or set `CC=xdlinker-cc`.
- CMake: `-DCMAKE_TOOLCHAIN_FILE=cmake/XDLinkerToolchain.cmake`, or `include(XDLinker)` and `xdlinker_enable(target)`.
- Meson: `--native-file meson/xdlinker-native.ini`.

In every case the whole build runs under `xdlinker build -- ...`.

## Out of scope for now

- Rust and Go linkers.
- Stack-slot and register-allocation changes, which would need a compiler plugin.
- Install-time relinking.

## Layout

| Path | Role |
|---|---|
| `src/xdlinker.c` | `xdlinker` subcommands: `build`, `verify` |
| `src/seed.c`, `src/seed.h` | getrandom, sealed memfd, fd handoff, wipe |
| `src/prng.c`, `src/prng.h` | keyed PRNG (ChaCha20 or SipHash-based) |
| `src/wrap.c` | the `xdlinker-cc`, `xdlinker-c++` and `xdlinker-ld` personalities (chosen by argv[0]) |
| `src/run.c`, `src/run.h` | fork + execvp of an argv array, stdout piped back: no shell anywhere |
| `src/order.c`, `src/order.h` | collect the input sections and write the ordering file |
| `src/verify.c` | the permutation check |
| `cmake/` `meson/` `mk/` | build system adapters |
| `tests/` | `run.sh`, `metachar.sh` and `unit.c`, plus a sample project built with each adapter |

## Related projects

- [juno](https://github.com/JunoVM/JunoVM): rootless sandboxes; `make diverse` builds juno through xdlinker so every build has its own layout.
- [junocode](https://github.com/JunoVM/junocode): an AI coding agent working in juno cells; `make juno` builds it a diversified juno.
- [junoworks](https://github.com/JunoVM/junoworks): a local web app for workflows of juno cells and agents.
- [chnonroot](https://github.com/JunoVM/chnonroot): a rootless, hardened `chroot`.

## Licence

LGPL-2.1-or-later. See `LICENSE`.
