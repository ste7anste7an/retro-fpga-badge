#include "program.h"
program_result program_read(FILE *f,bool cmd,program_writer writer,void *context,uint16_t *entry,size_t *total){
 *total=0;bool block_seen=false;
 if(!cmd){
  int b;do{b=fgetc(f);}while(b==0);
  if(b!=0xa5||fgetc(f)!=0x55)return PROGRAM_FORMAT;
  for(unsigned i=0;i<6;i++)if(fgetc(f)==EOF)return PROGRAM_TRUNCATED;
 }
 while(1){
  int kind=fgetc(f),length=fgetc(f);if(kind<0||length<0)return PROGRAM_TRUNCATED;
  if((cmd&&kind==2)||(!cmd&&kind==0x78)){
   int lo=cmd?fgetc(f):length,hi=fgetc(f);
   if(lo<0||hi<0||!block_seen)return PROGRAM_TRUNCATED;
   *entry=(uint16_t)(lo|(hi<<8));return *entry>=0x4000&&*entry<0xc000?PROGRAM_OK:PROGRAM_RANGE;
  }
  if(cmd&&kind>=3&&kind<=31){while(length--)if(fgetc(f)==EOF)return PROGRAM_TRUNCATED;continue;}
  if((cmd&&kind!=1)||(!cmd&&kind!=0x3c))return PROGRAM_FORMAT;
  unsigned n=cmd?((length-2)&255):(unsigned)length;if(n==0)n=256;
  int lo=fgetc(f),hi=fgetc(f);if(lo<0||hi<0)return PROGRAM_TRUNCATED;
  uint16_t address=lo|(hi<<8);if(address<0x3c00||(uint32_t)address+n>0xc000)return PROGRAM_RANGE;
  uint8_t data[256];if(fread(data,1,n,f)!=n)return PROGRAM_TRUNCATED;
  if(!cmd){
   unsigned sum=lo+hi;for(unsigned i=0;i<n;i++)sum+=data[i];
   int checksum=fgetc(f);if(checksum<0)return PROGRAM_TRUNCATED;
   if(checksum!=(int)(sum&255))return PROGRAM_CHECKSUM;
  }
  if(writer&&writer(address,data,n,context)!=0)return PROGRAM_WRITE;
  block_seen=true;*total+=n;
 }
}
