#!/bin/sh
# out/marker-a: slot B pending
set -eu
cd "$(dirname "$0")"; N=../northstar; mkdir -p out
cc -std=c11 -D_POSIX_C_SOURCE=200809L -I$N/include $N/tests/make_marker.c $N/src/marker_codec.c $N/src/boot_state.c -o out/mkm
rm -f out/marker-a; out/mkm out/marker-a pending
