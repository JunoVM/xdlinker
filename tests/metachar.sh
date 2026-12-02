#!/bin/sh
# Copyright 2026, Dario Casalinuovo. All rights reserved.
# No shell is ever handed a tool-controlled string: a path or driver name
# carrying ' ; and a space (a'b; touch PWNED) must be passed to execvp
# verbatim, so it can neither run touch nor break the command line.
# Cases (each prints PASS/FAIL NAME - detail, then SUMMARY):
#  verify-path    xdlinker verify on a reference file named a'b; touch PWNED.so
#  verify-outdir  xdlinker build --verify --out <weird dir>: the ref rm/cp
#  json-version   XDLINKER_CC=<weird> reaches the version probe, not a shell
#  wrap-cc / wrap-ld xdlinker-cc / xdlinker-ld exec the driver and probe it
# The test passes when every case either works or fails with a clean error
# (exit 0, 1 or 2, no shell diagnostics) and PWNED never appears.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BIN=$ROOT/build
XDLINKER=$BIN/xdlinker
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT INT TERM
P=0; F=0
pass() { P=$((P+1)); echo "PASS $1 - $2"; }
fail() { F=$((F+1)); echo "FAIL $1 - $2"; }
export LC_ALL=C
unset XDLINKER_SEED_FD XDLINKER_CC XDLINKER_CXX XDLINKER_LD_DRIVER

WEIRD="a'b; touch PWNED"
cd "$W" || exit 1
printf 'int f1(void) { return 1; }\n' >lib.c

# no shell ever ran the metacharacters, and the tool behaved (exit 0..2):
# every output file is also free of "sh: N: ..." diagnostics, which is what
# the pre-shell code left behind when a name with a quote reached system()/popen()
check() {
	name=$1; detail=$2; st=$3
	shift 3
	case $st in
	0|1|2) ;;
	*) fail "$name" "$detail (exit $st)"; return ;;
	esac
	for f in "$@"; do
		[ -f "$f" ] || continue
		if grep -q 'sh: [0-9]*:' "$f"; then
			fail "$name" "$detail (a shell reported: $(grep -m1 'sh: ' "$f"))"
			return
		fi
	done
	if [ -e PWNED ]; then
		fail "$name" "$detail (PWNED was created)"
		return
	fi
	pass "$name" "$detail"
}

# verify-path: a reference file whose name holds ' ; and a space
cc -O2 -fPIC -ffunction-sections -shared -o ref.so lib.c || exit 1
cp ref.so "$W/$WEIRD.so" || exit 1
"$XDLINKER" verify "$W/$WEIRD.so" "$W/ref.so" >v.log 2>&1
rc=$?
if [ $rc -eq 0 ]; then
	check verify-path "identical file found under its metacharacter name" $rc v.log
else
	check verify-path "clean error on the metacharacter name: $(tail -1 v.log)" $rc v.log
fi

# verify-outdir: build --verify copies the output aside and compares it,
# with a --out directory carrying the metacharacters
OUT="$W/$WEIRD"
mkdir "$OUT" || exit 1
"$XDLINKER" build --verify --out "$OUT" -- \
	sh -c 'printf x >"$1/stamp"' sh "$OUT" >vo.log 2>&1
rc=$?
if [ $rc -eq 0 ] && grep -q '"verify":true' "$OUT/diversity.json"; then
	check verify-outdir "two runs with a weird --out dir matched" $rc vo.log "$OUT/diversity.json"
else
	check verify-outdir "clean error: $(tail -1 vo.log)" $rc vo.log "$OUT/diversity.json"
fi

# json-version: XDLINKER_CC is split into words but never evaluated
mkdir wj || exit 1
XDLINKER_CC="$WEIRD" "$XDLINKER" build --out "$W/wj" -- true >wj.log 2>&1
rc=$?
if [ $rc -eq 0 ] && [ -f "$W/wj/diversity.json" ]; then
	check json-version "version probe ran and diversity.json was written" $rc wj.log "$W/wj/diversity.json"
else
	check json-version "clean error: $(tail -1 wj.log)" $rc wj.log "$W/wj/diversity.json"
fi

# wrap-driver: the compiler wrapper execs the driver, and the linker wrapper
# probes it with -print-prog-name=ld while a build is running
XDLINKER_CC="$WEIRD" "$BIN/xdlinker-cc" -c lib.c -o x.o >w1.log 2>&1
rc1=$?
check wrap-cc "xdlinker-cc refused the weird driver" $rc1 w1.log

cc -O2 -fPIC -ffunction-sections -c lib.c -o lib.o || exit 1
XDLINKER_LD_DRIVER="$WEIRD" "$XDLINKER" build -- "$BIN/xdlinker-ld" -shared \
	-o out.so lib.o >w2.log 2>&1
rc2=$?
check wrap-ld "xdlinker-ld probed and exec'd the weird driver" $rc2 w2.log

echo "SUMMARY metachar.sh: $P passed, $F failed"
[ "$F" -eq 0 ]
