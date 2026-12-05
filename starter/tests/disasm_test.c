#define CHIPS_UTIL_IMPL
#include "z80dasm.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
typedef struct{const uint8_t *in;unsigned pos,used;char out[96];} context;
static uint8_t input(void *u){context *c=u;return c->in[c->pos++];}
static void output(char b,void *u){context *c=u;c->out[c->used++]=b;}
static void check(const uint8_t *bytes,unsigned size,const char *word){context c={.in=bytes};uint16_t pc=z80dasm_op(0x4000,input,output,&c);assert(pc==0x4000+size);assert(strstr(c.out,word));}
int main(void){
 check((uint8_t[]){0x3e,0x42},2,"LD A");
 check((uint8_t[]){0xdd,0x21,0x34,0x12},4,"IX");
 check((uint8_t[]){0xfd,0xcb,0xfe,0x46},4,"BIT");
 check((uint8_t[]){0xed,0xb0},2,"LDIR");
 check((uint8_t[]){0xcb,0x7f},2,"BIT");
 check((uint8_t[]){0x18,0xfe},2,"4000");
 puts("Z80 disassembler: base, relative, CB, ED, DD and FD-CB opcodes: PASS");
}
