#!/bin/sh
# Build with memory and undefined-behaviour checks; -O0 and -O1 must agree.
set -eu
cd "$(dirname "$0")/.."
bin=$(mktemp)
cc -std=c11 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -I. ir/*.c frontend/*.c pass/*.c main.c -o "$bin"
export ASAN_OPTIONS=detect_leaks=0
fail=0
for f in tests/*.myc; do
  r0=0; o0=$("$bin" -O0 --verify-each "$f" 2>&1) || r0=$?
  r1=0; o1=$("$bin" -O1 --verify-each "$f" 2>&1) || r1=$?
  if [ "$r0" = "$r1" ] && [ "$o0" = "$o1" ] && ! echo "$o1" | grep -qE 'Sanitizer|runtime error'; then echo "ok   $f"
  else echo "FAIL $f (O0 rc=$r0, O1 rc=$r1)"; echo "$o1" | head -5; fail=1; fi
done
. tests/limits.sh
rm -f "$bin"; exit $fail
