#include <assert.h>
#define main unused_main
#include "kernel.c"
#undef main
int main(void){u8 h[32];sha256((const u8*)"abc",3,h);assert(h[0]==0xba&&h[1]==0x78&&h[30]==0x15&&h[31]==0xad);
 logev("a");logev("b");assert(verify());L[0].ev[0]='x';assert(!verify());
 assert(!go(NS_COMMITTING));puts("unit ok");}
