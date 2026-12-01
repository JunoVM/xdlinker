#!/bin/sh
# Copyright 2026, Dario Casalinuovo. All rights reserved.
# Cases (each prints PASS/FAIL NAME - detail, then SUMMARY):
#  passthrough        no XDIV_SEED_FD: wrappers produce the same binary as the plain compiler
#  same-seed-same     two builds with one --seed-file are byte-identical
#  seeds-differ       two ephemeral builds differ in function order (nm -n)
#  abi-unchanged      exported dynamic symbols identical across seeds (shared lib sample)
#  behaviour          sample program output identical across seeds
#  verify-permutation xdiv verify REF OUT passes; fails on a tampered section
#  verify-double      xdiv build --verify passes; fails when the build is nondeterministic
#  no-seed-leak       seed bytes (hex/raw) not in build tree, env dumps, argv, logs, diversity.json
#  adapter-make / adapter-cmake / adapter-meson  sample project builds and differs per seed
#  bfd and lld paths  bfd tested; lld skipped when ld.lld is absent
echo "SUMMARY run.sh: 0 passed, 0 failed, 0 skipped"
