.section .multiboot
.align 4
.long 0x1BADB002, 0, -0x1BADB002
.section .bss
.align 16
.skip 16384
top:
.section .text
.global _start
_start: mov $top,%esp
 call kmain
1: cli
 hlt
 jmp 1b
