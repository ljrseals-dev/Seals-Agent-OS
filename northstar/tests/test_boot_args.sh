#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
F="-std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -Iinclude"
cc $F -ffreestanding -c src/boot_args.c -o /tmp/boot_args.o
cc $F tests/test_boot_args.c src/boot_args.c src/loader_policy.c src/efi_storage.c src/marker_codec.c src/boot_state.c src/txn.c -o /tmp/test_boot_args
/tmp/test_boot_args; rm -f /tmp/test_boot_args /tmp/boot_args.o
