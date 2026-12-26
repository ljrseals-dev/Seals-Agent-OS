CFLAGS=-m32 -ffreestanding -fno-pie -fno-stack-protector -mgeneral-regs-only -O2 -fno-tree-loop-distribute-patterns -Wall -Wextra
kernel.elf: boot.s kernel.c linker.ld
	gcc $(CFLAGS) -nostdlib -static -no-pie -Wl,--build-id=none -T linker.ld boot.s kernel.c -o $@
run: kernel.elf
	qemu-system-i386 -kernel kernel.elf
test:
	gcc -DHOST -Wall t.c -o t && ./t && rm t
	gcc -DHOST -Wall kernel.c -o hosttest
	printf '1print(1)\n2y1eval(x)\n56u6f' | ./hosttest
