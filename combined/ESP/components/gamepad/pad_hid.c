#include "pad_hid.h"
#include <limits.h>
#include <string.h>
void pad_hid_reset(pad_hid *h){memset(h,0,sizeof(*h));}
typedef struct {uint32_t page,size,count,id;int32_t min,max;} globals;
static int slot(pad_hid *h,unsigned map,unsigned id){
 for(unsigned i=0;i<h->reports;i++)if(h->report[i].map==map&&h->report[i].id==id)return i;
 if(h->reports==PAD_REPORTS)return -1;
 unsigned i=h->reports++;h->report[i]=(pad_report){.map=map,.id=id};return i;
}
static bool useful(unsigned page,unsigned usage,bool array){
 if(array)return page==7||page==9||page==12;
 return page==7||page==9||page==12||(page==1&&(usage==0x30||usage==0x31||usage==0x39||(usage>=0x90&&usage<=0x93)));
}
bool pad_hid_descriptor(pad_hid *h,uint8_t map,const uint8_t *b,size_t n){
 globals g={0},stack[4];unsigned depth=0,usages[64],used=0,lo=0,hi=0;
 unsigned before_fields=h->fields,before_reports=h->reports;
 if(!b||!n||n>4096)return false;
 for(unsigned i=0;i<h->reports;i++)if(h->report[i].map==map)return false;
 for(size_t p=0;p<n;){
  unsigned prefix=b[p++];if(prefix==0xfe){if(p+2>n)goto bad;unsigned len=b[p];p+=2;if(p+len>n)goto bad;p+=len;continue;}
  unsigned size=prefix&3;if(size==3)size=4;if(p+size>n)goto bad;
  uint32_t value=0;for(unsigned i=0;i<size;i++)value|=(uint32_t)b[p++]<<(i*8);
  int32_t signed_value=(int32_t)value;if(size&&size<4&&(value&(1u<<(size*8-1))))signed_value=(int32_t)(value|(~0u<<(size*8)));
  unsigned type=(prefix>>2)&3,tag=prefix>>4;
  if(type==1){switch(tag){
   case 0:g.page=value;break;case 1:g.min=signed_value;break;case 2:g.max=g.min<0?signed_value:(int32_t)value;break;
   case 7:g.size=value;break;case 8:if(!value||value>255)goto bad;g.id=value;break;case 9:g.count=value;break;
   case 10:if(depth==4)goto bad;stack[depth++]=g;break;case 11:if(!depth)goto bad;g=stack[--depth];break;
  }}else if(type==2){if(tag==0){if(used==64)goto bad;usages[used++]=value;}else if(tag==1)lo=value;else if(tag==2)hi=value;
  }else if(type==0){
   if(tag==8){
    if(g.size>32||g.count>1024||g.size*g.count>8192)goto bad;
    int s=slot(h,map,g.id);if(s<0)goto bad;
    pad_report *r=&h->report[s];if((unsigned)r->bits+g.size*g.count>8192)goto bad;
    bool array=!(value&2);
    for(unsigned i=0;i<g.count;i++){
     unsigned usage=used?usages[i<used?i:used-1]:(hi>=lo&&lo?lo+(i<hi-lo?i:hi-lo):0);
     unsigned page=usage>0xffff?usage>>16:g.page;usage&=0xffff;
     if(g.size&&!(value&1)&&!(value&4)&&useful(page,usage,array)){
      if(h->fields==PAD_FIELDS)goto bad;
      h->field[h->fields++]=(pad_field){.offset=r->bits+i*g.size,.page=page,.usage=usage,.min=g.min,.max=g.max,.size=g.size,.slot=s,.array=array};
     }
    }
    r->bits+=g.size*g.count;
   }
   used=lo=hi=0;
  }
 }
 if(depth||h->fields==before_fields)goto bad;
 return true;
 bad:
 h->fields=before_fields;h->reports=before_reports;return false;
}
static uint32_t bits(const uint8_t *b,unsigned off,unsigned size){uint32_t v=0;for(unsigned i=0;i<size;i++)v|=(uint32_t)((b[(off+i)/8]>>((off+i)%8))&1)<<i;return v;}
static void keyboard(pad_tokens *t,unsigned key){
 if(key<4||key>255)return;
 pad_add(t,0x200+key);
 switch(key){case 0x4f:pad_add(t,1);break;case 0x50:pad_add(t,2);break;case 0x52:pad_add(t,3);break;case 0x51:pad_add(t,4);break;}
}
bool pad_hid_input(pad_hid *h,uint8_t map,uint8_t id,const uint8_t *b,size_t n,pad_tokens *out){
 int s=-1;for(unsigned i=0;i<h->reports;i++)if(h->report[i].map==map&&h->report[i].id==id){s=i;break;}
 if(s<0||!b||n*8<h->report[s].bits)return false;
 pad_tokens t={0};
 for(unsigned i=0;i<h->fields;i++){
  const pad_field *f=&h->field[i];if(f->slot!=(unsigned)s)continue;
  uint32_t raw=bits(b,f->offset,f->size);int32_t v=(int32_t)raw;
  if(f->min<0&&f->size<32&&(raw&(1u<<(f->size-1))))v=(int32_t)(raw|(~0u<<f->size));
  if(f->array){if(f->page==7){if(v>=1&&v<=3)return false;keyboard(&t,raw);}else if(raw&&raw<256)pad_add(&t,(f->page==9?0x100:0x300)+raw);continue;}
  if(f->page==7){if(raw)keyboard(&t,f->usage);}
  else if(f->page==9||f->page==12){if(raw&&f->usage&&f->usage<256)pad_add(&t,(f->page==9?0x100:0x300)+f->usage);}
  else if(f->usage==0x39){
   int64_t hat=(int64_t)v-f->min;
   if(v<=f->max&&hat>=0&&hat<8){if(hat==7||hat==0||hat==1)pad_add(&t,3);if(hat>=1&&hat<=3)pad_add(&t,1);if(hat>=3&&hat<=5)pad_add(&t,4);if(hat>=5&&hat<=7)pad_add(&t,2);}
  }else if(f->usage==0x30||f->usage==0x31){
   int64_t range=(int64_t)f->max-f->min,position=(int64_t)v-f->min;
   if(range>1&&v>=f->min&&v<=f->max){if(position*4<range)pad_add(&t,f->usage==0x30?2:3);if(position*4>range*3)pad_add(&t,f->usage==0x30?1:4);}
  }else if(raw){unsigned token=f->usage==0x90?3:f->usage==0x91?4:f->usage==0x92?1:2;pad_add(&t,token);}
 }
 h->report[s].active=t;memset(out,0,sizeof(*out));
 for(unsigned i=0;i<h->reports;i++)for(unsigned w=0;w<PAD_WORDS;w++)out->bits[w]|=h->report[i].active.bits[w];
 return true;
}
