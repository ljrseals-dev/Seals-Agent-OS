#!/bin/sh
# Builds BOOTX64.EFI with plain gcc and GNU ld (no gnu-efi needed).
set -eu
cd "$(dirname "$0")"
N=../northstar; mkdir -p out
# keep only the OS-free parts of two sources that also hold POSIX file helpers
awk '/^\/\* Purpose: read seq of a copy/{exit} !/#include <(errno|fcntl|stdio|stdlib|string|unistd)\.h>/' $N/src/txn.c > out/txn_core.c
awk '/^\/\* Purpose: read and decode/{exit} !/#include <(stdio|string)\.h>/' $N/src/boot_state.c > out/state_core.c
F="-std=c11 -ffreestanding -fpie -fno-ident -fcf-protection=none -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -mno-red-zone -mgeneral-regs-only -fno-tree-loop-distribute-patterns -O2 -Wall -I$N/include"
printf '.section .reloc,"a"\n.long 0\n.long 8\n' > out/reloc.s
i=0; O=""
for c in main.c $N/src/boot_args.c $N/src/loader_policy.c $N/src/efi_storage.c $N/src/marker_codec.c out/txn_core.c out/state_core.c; do
  i=$((i+1)); gcc $F -c $c -o out/$i.o; O="$O out/$i.o"; done
as out/reloc.s -o out/reloc.o
ld -m i386pep --subsystem 10 -e efi_main --image-base 0x400000 -o out/BOOTX64.EFI $O out/reloc.o
echo built out/BOOTX64.EFI
