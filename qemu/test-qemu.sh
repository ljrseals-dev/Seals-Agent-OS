#!/bin/sh
# Boots the selector four times in real QEMU: expect slot B, B, B, then A. Exit 77 = cannot run here.
set -eu
cd "$(dirname "$0")"
for t in qemu-system-x86_64 mformat; do command -v $t >/dev/null || { echo "$t is not installed"; exit 77; }; done
mkdir -p out; pid=""; trap '[ -z "$pid" ] || kill "$pid" 2>/dev/null || true' EXIT
first=reset
for want in B B B A; do
  sh run-qemu.sh $first </dev/null >out/serial.log 2>&1 & pid=$!; first=""
  n=0; while ! grep -aqE 'slot [AB]:' out/serial.log; do
    n=$((n+1)); [ $n -lt 180 ] && kill -0 $pid 2>/dev/null || { echo "no slot line"; tail -c 1500 out/serial.log; exit 1; }
    sleep 0.5
  done
  kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true; pid=""
  grep -aq "slot $want:" out/serial.log || { echo "expected slot $want"; grep -a 'slot ' out/serial.log; exit 1; }
  echo "boot chose slot $want"
done
