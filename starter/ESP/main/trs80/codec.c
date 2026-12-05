#include "codec.h"
#include <string.h>
#include "font.h"
size_t cas_encode(cas_encoder *s,uint8_t byte,uint16_t out[16]) {
 size_t n=0;if(!s->pending)s->pending=1000;
 for(int bit=7;bit>=0;--bit){
  out[n++]=s->pending;
  if(byte&(1u<<bit)){out[n++]=1000;s->pending=1000;}else s->pending=2000;
 }
 if(!s->synced && byte==0xa5){s->synced=true;s->pending+=1000;}
 return n;
}
bool cas_decode(cas_decoder *s,uint16_t us,uint8_t *out){
 bool bit;
 if(us<650 || us>3500){s->half=false;s->synced=false;s->bits=0;s->shift=0;return false;}
 if(s->half){s->half=false;bit=true;}
 else if(us<1500){s->half=true;return false;}
 else bit=false;
 s->shift=(uint8_t)((s->shift<<1)|bit);
 if(!s->synced){if(s->shift!=0xa5)return false;s->synced=true;s->bits=0;*out=0xa5;return true;}
 if(++s->bits<8)return false;
 s->bits=0;*out=s->shift;return true;
}
bool trs80_key(uint8_t c,uint8_t rows[8]){
 memset(rows,0,8);
 if(c>='a'&&c<='z')c-=32;
 if(c>='@'&&c<='Z'){unsigned n=c-'@';rows[n/8]=1u<<(n%8);return true;}
 if(c>='0'&&c<='9'){unsigned n=c-'0';rows[4+n/8]=1u<<(n%8);return true;}
 const char *normal=":;,-./",*shifted="*+<=>?";
 for(unsigned i=0;i<6;i++){
  if(c==(uint8_t)normal[i] || c==(uint8_t)shifted[i]){
   rows[5]=1u<<(i+2);rows[7]=c==(uint8_t)shifted[i]?1:0;return true;
  }
 }
 if(c>='!'&&c<=')'){unsigned n=c-'!'+1;rows[4+n/8]=1u<<(n%8);rows[7]=1;return true;}
 if(c=='\r'||c=='\n')rows[6]=1;
 else if(c==12)rows[6]=2; // clear
 else if(c==3||c==27)rows[6]=4; // break
 else if(c==8||c==127)rows[6]=32;
 else if(c==' ')rows[6]=128;
 else return false;
 return true;
}
void trs80_render_row(const uint8_t *vram,unsigned row,bool wide,uint16_t *pixels){
 unsigned cols=wide?32:64,cell=wide?10:5;
 for(unsigned y=0;y<12;y++)for(unsigned x=0;x<320;x++){
  unsigned col=x/cell,cx=(x%cell)/(wide?2:1);
  uint8_t v=vram[row*64+col*(wide?2:1)];bool on=false;
  if(col<cols){
   if(v&0x80){unsigned block=(y/4)*2+(cx<2?0:1);on=(v&(1u<<block))!=0;}
   else if(y>=2&&y<9&&cx<4){unsigned c=v&127;if(c<32)c+=64;on=(font4x7[c-32][y-2]&(8u>>cx))!=0;}
  }
  // RGB565 wire byte order for green phosphor on black.
  pixels[y*320+x]=on?0xe007:0;
 }
}
