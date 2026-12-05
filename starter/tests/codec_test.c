#include "codec.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void roundtrip(void){
 uint8_t input[260];memset(input,0,4);input[4]=0xa5;
 for(unsigned i=5;i<sizeof(input);i++)input[i]=(uint8_t)(i*73+19);
 cas_encoder enc={0};cas_decoder dec={0};uint8_t output[300];size_t used=0;bool first=true;
 for(unsigned i=0;i<sizeof(input);i++){
  uint16_t events[16];size_t n=cas_encode(&enc,input[i],events);
  for(size_t j=0;j<n;j++){
   if(first){first=false;continue;}uint8_t b;
   if(cas_decode(&dec,events[j],&b))output[used++]=b;
  }
 }
 uint8_t b;if(cas_decode(&dec,dec.half?1000:2000,&b))output[used++]=b;
 assert(used==sizeof(input)-4);assert(!memcmp(output,input+4,used));
 assert(!cas_decode(&dec,65000,&b));assert(!dec.synced);
}
int main(void){
 roundtrip();uint8_t rows[8];assert(trs80_key('a',rows)&&rows[0]==2);
 assert(trs80_key('"',rows)&&rows[4]==4&&rows[7]==1);
 assert(trs80_key(' ',rows)&&rows[6]==128);
 assert(trs80_key('\r',rows)&&rows[6]==1);
 assert(trs80_key('?',rows)&&rows[5]==128&&rows[7]==1);
 uint8_t vram[1024];uint16_t pixels[320*12];memset(vram,32,1024);
 vram[0]=0x81;trs80_render_row(vram,0,false,pixels);
 assert(pixels[0]!=0&&pixels[1]!=0&&pixels[2]==0&&pixels[4*320]==0);
 vram[0]=0xbf;trs80_render_row(vram,0,true,pixels);
 for(unsigned y=0;y<12;y++)for(unsigned x=0;x<10;x++)assert(pixels[y*320+x]!=0);
 assert(pixels[10]==0);puts("cassette codec, keyboard matrix and renderer: PASS");
 // Lowercase r must be a letter, not the digit 2 from the old six-bit mask.
 memset(vram,32,1024);vram[0]='r';trs80_render_row(vram,0,false,pixels);
 assert(pixels[2*320]==0&&pixels[4*320]!=0&&pixels[4*320+1]==0&&pixels[4*320+2]!=0);
 uint16_t alias[320*12];
 for(unsigned c=0;c<32;c++){
  vram[0]=c;trs80_render_row(vram,0,false,pixels);
  vram[0]=c+64;trs80_render_row(vram,0,false,alias);
  assert(!memcmp(pixels,alias,sizeof(pixels)));
 }
 puts("Renderer lowercase and low-code uppercase aliases: PASS");
}
