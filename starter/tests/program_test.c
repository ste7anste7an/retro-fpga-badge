#include "program.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t memory[65536];
static int store(uint16_t a,const uint8_t *b,size_t n,void *context){(void)context;memcpy(memory+a,b,n);return 0;}
static FILE *file(const uint8_t *data,size_t n){FILE *f=tmpfile();assert(f);assert(fwrite(data,1,n,f)==n);rewind(f);return f;}
int main(void){
 const uint8_t cas[]={0,0,0xa5,0x55,'T','E','S','T',' ',' ',0x3c,3,0,0x42,0x3e,0x42,0xc9,0x8b,0x78,0,0x42};
 uint16_t entry;size_t total;FILE *f=file(cas,sizeof(cas));
 assert(program_read(f,false,store,NULL,&entry,&total)==PROGRAM_OK);fclose(f);
 assert(entry==0x4200&&total==3&&memory[0x4200]==0x3e&&memory[0x4202]==0xc9);
 uint8_t bad[sizeof(cas)];memcpy(bad,cas,sizeof(cas));bad[17]^=1;f=file(bad,sizeof(bad));
 assert(program_read(f,false,NULL,NULL,&entry,&total)==PROGRAM_CHECKSUM);fclose(f);
 for(unsigned n=254;n<=256;n++){
  uint8_t cmd[270]={1,(n+2)&255,0,0x50};for(unsigned i=0;i<n;i++)cmd[4+i]=i;
  cmd[4+n]=2;cmd[5+n]=0;cmd[6+n]=0;cmd[7+n]=0x50;
  f=file(cmd,n+8);assert(program_read(f,true,store,NULL,&entry,&total)==PROGRAM_OK);fclose(f);
  assert(total==n&&entry==0x5000&&memory[0x5000+n-1]==(uint8_t)(n-1));
 }
 const char *names[]={"Cosmic_Fighter","Attack_Force","Defense_Command","Galaxy_Invasion","Galaxy_Invasion_Plus","Meteor_Mission_I","Meteor_Mission_II","Robot_Attack","Super_Nova","Weerd"};
 for(unsigned i=0;i<10;i++){
  char path[128];snprintf(path,sizeof(path),"games/%s.cas",names[i]);f=fopen(path,"rb");assert(f);
  assert(program_read(f,false,NULL,NULL,&entry,&total)==PROGRAM_OK);rewind(f);
  assert(program_read(f,false,store,NULL,&entry,&total)==PROGRAM_OK);fclose(f);
 }
 puts("Instant loader: CAS checksums, CMD length wraps, verified block delivery and all ten game files: PASS");
}
