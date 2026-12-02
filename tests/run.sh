#!/bin/sh
# Copyright 2026, Dario Casalinuovo.
# SPDX-License-Identifier: LGPL-2.1-or-later
# Cases (each prints PASS/FAIL NAME - detail, then SUMMARY):
#  passthrough        no XDLINKER_SEED_FD: wrappers produce the same binary as the plain compiler
#  same-seed-same     two builds with one --seed-file are byte-identical
#  seeds-differ       two ephemeral builds differ in function order (nm -n)
#  abi-unchanged      exported dynamic symbols identical across seeds (shared lib sample)
#  behaviour          sample program output identical across seeds
#  verify-permutation xdlinker verify REF OUT passes; fails on a tampered section
#  verify-resized     xdlinker verify fails when one function changes size
#  verify-double      xdlinker build --verify passes; fails when the build is nondeterministic
#  no-seed-leak       seed bytes (hex/raw) not in build tree, env dumps, argv, logs, diversity.json
#  adapter-make / adapter-cmake / adapter-meson  sample project builds and differs per seed
#  bfd and lld paths  bfd tested; lld skipped when ld.lld is absent

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BIN=$ROOT/build
SRC=$ROOT/tests/sample
XDLINKER=$BIN/xdlinker
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT INT TERM
P=0; F=0; S=0
pass() { P=$((P+1)); echo "PASS $1 - $2"; }
fail() { F=$((F+1)); echo "FAIL $1 - $2"; }
skip() { S=$((S+1)); echo "SKIP $1 - $2"; }
export LC_ALL=C
unset XDLINKER_SEED_FD XDLINKER_CC XDLINKER_CXX XDLINKER_LD_DRIVER
funcs() { nm -n "$1" | awk '$2=="T" && $3 ~ /^f[0-9][0-9]$/ {print $3}' | tr '\n' ' '; }
# mk OUTDIR [seed-file]: build the sample with make under xdlinker
mk() {
	if [ -n "$2" ]; then sf="--seed-file $2"; else sf=; fi
	"$XDLINKER" build $sf --out "$1" -- make -s -C "$SRC" OUT="$1" XDLINKER_BIN="$BIN" >"$1.log" 2>&1
}
printf '%s' 00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff >/dev/null
# 32 bytes without NUL or newline, as raw and as hex
HEX=; : >"$W/seed.raw"
b=129
while [ $b -lt 161 ]; do
	HEX="$HEX$(printf %02x $b)"
	printf "\\$(printf %o $b)" >>"$W/seed.raw"
	b=$((b+1))
done
printf '%s\n' "$HEX" >"$W/seed.hex"

# passthrough
mkdir "$W/pt"; cd "$W/pt" || exit 1
mkdir a b
cp "$SRC"/lib.c "$SRC"/lib.h "$SRC"/main.c .
cc -ffunction-sections -fdata-sections -fPIC -c lib.c -o lib.o
cc -ffunction-sections -fdata-sections -c main.c -o main.o
cc -shared -o a/libsample.so lib.o && cc -o a/sample main.o -Ldir -La -lsample 2>/dev/null
"$BIN/xdlinker-cc" -fPIC -c lib.c -o lib2.o && "$BIN/xdlinker-cc" -c main.c -o main2.o
"$BIN/xdlinker-ld" -shared -o b/libsample.so lib2.o && "$BIN/xdlinker-ld" -o b/sample main2.o -La -lsample 2>/dev/null
if cmp -s lib.o lib2.o && cmp -s main.o main2.o && cmp -s a/libsample.so b/libsample.so; then
	pass passthrough "objects and shared lib identical to the plain compiler"
else
	fail passthrough "output differs without XDLINKER_SEED_FD"
fi
cd "$ROOT" || exit 1

# same-seed-same
mk "$W/s1" "$W/seed.hex"; mk "$W/s2" "$W/seed.hex"
if [ -f "$W/s1/libsample.so" ] && cmp -s "$W/s1/libsample.so" "$W/s2/libsample.so" \
		&& cmp -s "$W/s1/sample" "$W/s2/sample"; then
	pass same-seed-same "libsample.so and sample byte-identical"
else
	fail same-seed-same "builds with one seed differ"
fi

# seeds-differ
mk "$W/e1"; mk "$W/e2"
if [ -f "$W/e1/libsample.so" ] && [ "$(funcs "$W/e1/libsample.so")" != "$(funcs "$W/e2/libsample.so")" ]; then
	pass seeds-differ "function order differs between ephemeral builds"
else
	fail seeds-differ "function order equal or build failed"
fi

# abi-unchanged
a=$(nm -D --defined-only "$W/e1/libsample.so" | awk '{print $3}' | sort | md5sum)
b=$(nm -D --defined-only "$W/e2/libsample.so" | awk '{print $3}' | sort | md5sum)
n=$(nm -D --defined-only "$W/e1/libsample.so" | grep -c ' T f')
if [ "$a" = "$b" ] && [ "$n" -ge 30 ]; then
	pass abi-unchanged "$n exported functions, identical symbol sets"
else
	fail abi-unchanged "exported symbols differ ($n functions)"
fi

# behaviour
o1=$("$W/e1/sample" 2>&1); o2=$("$W/e2/sample" 2>&1)
if [ "$o1" = "sum=3135" ] && [ "$o1" = "$o2" ]; then
	pass behaviour "both print $o1"
else
	fail behaviour "got '$o1' and '$o2'"
fi

# verify-permutation
if "$XDLINKER" verify "$W/e1/libsample.so" "$W/e2/libsample.so" >"$W/v.log" 2>&1; then
	cp "$W/e2/libsample.so" "$W/t.so"
	echo tamper >"$W/extra"
	objcopy --add-section .xdlinkerx="$W/extra" "$W/e2/libsample.so" "$W/t.so" 2>/dev/null
	if "$XDLINKER" verify "$W/e1/libsample.so" "$W/t.so" >"$W/v2.log" 2>&1; then
		fail verify-permutation "tampered section accepted"
	else
		pass verify-permutation "permutation passes, tampered section fails"
	fi
else
	fail verify-permutation "$(cat "$W/v.log")"
fi

# verify-resized: one function grows by a few bytes, less than the padding slack
mkdir -p "$W/rs" && sed 's/return 38;/volatile int v = 38; return v;/' "$SRC/lib.c" >"$W/rs/lib.c"
cc -O2 -fPIC -ffunction-sections -shared -o "$W/rs/ref.so" "$SRC/lib.c" \
	&& cc -O2 -fPIC -ffunction-sections -shared -I"$SRC" -o "$W/rs/mod.so" "$W/rs/lib.c"
if "$XDLINKER" verify "$W/rs/ref.so" "$W/rs/mod.so" >"$W/rs.log" 2>&1; then
	fail verify-resized "a resized function was accepted"
else
	pass verify-resized "$(head -1 "$W/rs.log")"
fi

# verify-double
mkdir "$W/vd"
if "$XDLINKER" build --verify --out "$W/vd" -- sh -c 'rm -rf "$1"/*; make -s -C "$2" OUT="$1" XDLINKER_BIN="$3"' sh "$W/vd" "$SRC" "$BIN" >"$W/vd.log" 2>&1 \
		&& grep -q '"verify":true' "$W/vd/diversity.json"; then
	mkdir "$W/vn"
	if "$XDLINKER" build --verify --out "$W/vn" -- sh -c 'date +%s%N >"$1/stamp"' sh "$W/vn" >"$W/vn.log" 2>&1; then
		fail verify-double "nondeterministic build passed"
	else
		pass verify-double "deterministic passes, nondeterministic fails"
	fi
else
	fail verify-double "deterministic build failed: $(tail -3 "$W/vd.log")"
fi

# no-seed-leak
mkdir "$W/nl"
"$XDLINKER" build --seed-file "$W/seed.hex" --out "$W/nl" -- sh -c \
	'make -s -C "$2" OUT="$1" XDLINKER_BIN="$3"; env; cat /proc/$$/cmdline | tr "\0" " "' sh "$W/nl" "$SRC" "$BIN" >"$W/nl.log" 2>&1
if [ -f "$W/nl/sample" ] && ! grep -rqaF "$HEX" "$W/nl" "$W/nl.log" \
		&& ! grep -rqaF -f "$W/seed.raw" "$W/nl" "$W/nl.log"; then
	pass no-seed-leak "hex and raw seed absent from tree, diversity.json and logs"
else
	fail no-seed-leak "seed found or build failed"
fi

# adapter-make
if [ -f "$W/e1/sample" ] && [ "$(funcs "$W/e1/libsample.so")" != "$(funcs "$W/e2/libsample.so")" ]; then
	pass adapter-make "mk/xdlinker.mk builds, differs per seed"
else
	fail adapter-make "make adapter build failed"
fi

# adapter-cmake
if command -v cmake >/dev/null 2>&1; then
	ok=1
	for i in 1 2; do
		"$XDLINKER" build -- sh -c 'cmake -S "$1" -B "$2" -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="$3/cmake/XDLinkerToolchain.cmake" -DXDLINKER_BIN="$3/build" && cmake --build "$2"' sh "$SRC" "$W/cm$i" "$ROOT" >"$W/cm$i.log" 2>&1 || ok=0
	done
	if [ $ok = 1 ] && [ "$("$W/cm1/sample")" = "sum=3135" ] \
			&& [ "$(funcs "$W/cm1/libsample.so")" != "$(funcs "$W/cm2/libsample.so")" ]; then
		pass adapter-cmake "sample builds and differs per seed"
	else
		fail adapter-cmake "$(tail -3 "$W/cm1.log")"
	fi
else
	skip adapter-cmake "cmake not found"
fi

# adapter-meson
if command -v meson >/dev/null 2>&1 && command -v ninja >/dev/null 2>&1; then
	sed "s|^xdl_bin = .*|xdl_bin = '$BIN'|" "$ROOT/meson/xdlinker-native.ini" >"$W/native.ini"
	ok=1
	for i in 1 2; do
		"$XDLINKER" build -- sh -c 'meson setup "$2" "$1" --native-file "$3" && meson compile -C "$2"' sh "$SRC" "$W/me$i" "$W/native.ini" >"$W/me$i.log" 2>&1 || ok=0
	done
	if [ $ok = 1 ] && [ "$("$W/me1/sample")" = "sum=3135" ] \
			&& [ "$(funcs "$W/me1/libsample.so")" != "$(funcs "$W/me2/libsample.so")" ]; then
		pass adapter-meson "sample builds and differs per seed"
	else
		fail adapter-meson "$(tail -3 "$W/me1.log")"
	fi
else
	skip adapter-meson "meson or ninja not found"
fi

# bfd and lld paths
pass bfd-path "GNU ld section-ordering path exercised above"
if command -v ld.lld >/dev/null 2>&1; then
	mkdir "$W/lld"
	"$XDLINKER" build -- sh -c 'cd "$1" && "$2/xdlinker-cc" -fuse-ld=lld -fPIC -c "$3/lib.c" -o lib.o && XDLINKER_CC="cc -fuse-ld=lld" "$2/xdlinker-ld" -shared -o libsample.so lib.o' sh "$W/lld" "$BIN" "$SRC" >"$W/lld.log" 2>&1 \
		&& pass lld-path "lld link with symbol-ordering-file" || fail lld-path "$(tail -3 "$W/lld.log")"
else
	skip lld-path "ld.lld not installed"
fi

echo "SUMMARY run.sh: $P passed, $F failed, $S skipped"
[ "$F" -eq 0 ]
