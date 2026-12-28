#!/bin/sh
# Needs: gcc, binutils, mtools, qemu-system-x86, ovmf
set -eu
cd "$(dirname "$0")"
sh build.sh
[ -f out/esp.img ] && [ "${1:-}" != reset ] || {
  sh mkmarker.sh
  dd if=/dev/zero of=out/esp.img bs=1M count=64 status=none
  mformat -i out/esp.img -F ::
  mmd -i out/esp.img ::/EFI ::/EFI/BOOT ::/EFI/NORTHSTAR
  mcopy -i out/esp.img out/marker-a ::/EFI/NORTHSTAR/marker-a
}
mcopy -o -i out/esp.img out/BOOTX64.EFI ::/EFI/BOOT/BOOTX64.EFI
for f in "${OVMF:-}" /usr/share/ovmf/OVMF.fd /usr/share/qemu/OVMF.fd; do [ -f "$f" ] && break; done
[ -f "$f" ] || { echo "OVMF not found; set OVMF=/path/OVMF.fd"; exit 1; }
exec qemu-system-x86_64 -machine q35 -m 256 -bios "$f" -drive format=raw,file=out/esp.img -net none -nographic
