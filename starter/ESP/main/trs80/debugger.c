#include "debugger.h"
#include "settings.h"
#include "program.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#define CHIPS_UTIL_IMPL
#include "z80dasm.h"
#define CONTROL 0xf050
#define BOOT_PC 0xf052
#define BOOT_SP 0xf054
#define BREAK_PC 0xf056
#define BREAK_ENABLE 0xf058
#define SNAPSHOT 0xf060
static SemaphoreHandle_t control_lock;
void debugger_init(void){control_lock=xSemaphoreCreateMutex();configASSERT(control_lock);}
static esp_err_t set_word(uint16_t reg,uint16_t word){uint8_t b[]={word,word>>8};return machine_write(reg,b,2);}
static esp_err_t paused(void){
 esp_err_t e=machine_set(CONTROL,1);if(e!=ESP_OK)return e;
 for(unsigned i=0;i<2000;i++){
  uint8_t s; e=machine_get(CONTROL,&s);if(e!=ESP_OK)return e;
  if(!(s&1)||(s&2))return ESP_OK;
  vTaskDelay(pdMS_TO_TICKS(1));
 }
 return ESP_ERR_TIMEOUT;
}
esp_err_t debugger_control(const char *action,uint16_t address,bool enabled){
 xSemaphoreTake(control_lock,portMAX_DELAY);esp_err_t e=ESP_ERR_INVALID_ARG;
 if(!strcmp(action,"pause")){tape_stop();e=paused();}
 else if(!strcmp(action,"resume"))e=machine_set(CONTROL,2);
 else if(!strcmp(action,"disable")){
  e=machine_set(BREAK_ENABLE,0);
  if(e==ESP_OK)e=machine_set(CONTROL,2);
 }
 else if(!strcmp(action,"step")){
  tape_stop();e=paused();
  if(e==ESP_OK)e=machine_set(CONTROL,4);
  if(e==ESP_OK){
   // SPI command completion is much slower than one T state; status polling
   // cannot run ahead of the hardware accepting the step command.
   for(unsigned i=0;i<2000;i++){
    uint8_t s;e=machine_get(CONTROL,&s);if(e!=ESP_OK||(s&2))break;
    if(i==1999)e=ESP_ERR_TIMEOUT;else vTaskDelay(pdMS_TO_TICKS(1));
   }
  }
 }else if(!strcmp(action,"breakpoint")){
  e=machine_set(BREAK_ENABLE,0);if(e==ESP_OK)e=set_word(BREAK_PC,address);if(e==ESP_OK)e=machine_set(BREAK_ENABLE,enabled);
 }else if(!strcmp(action,"reset")){
  tape_stop();keyboard_clear();machine_boot();e=ESP_OK;
 }
 xSemaphoreGive(control_lock);return e;
}
static esp_err_t cpu_read(uint16_t address,uint8_t *out,size_t size){
 uint8_t keys[8];bool have_keys=false;
 while(size){
  unsigned limit;
  if(address<0x3000)limit=0x3000;
  else if(address>=0x3c00&&address<0xc000)limit=0xc000;
  else if(address>=0x3800&&address<0x3c00){
   if(!have_keys){esp_err_t e=machine_read(REG_KEYS,keys,8);if(e!=ESP_OK)return e;have_keys=true;}
   uint8_t v=0;for(unsigned r=0;r<8;r++)if(address&(1u<<r))v|=keys[r];
   *out++=v;address++;size--;continue;
  }else{
   *out++=0xff;address++;size--;continue;
  }
  size_t n=limit-address;if(n>size)n=size;
  esp_err_t e=machine_read(address,out,n);if(e!=ESP_OK)return e;
  out+=n;address+=n;size-=n;
 }
 return ESP_OK;
}
typedef struct{uint8_t data[160];size_t pos,used;char text[96];} disasm_context;
static uint8_t disasm_input(void *arg){disasm_context *c=arg;return c->pos<sizeof(c->data)?c->data[c->pos++]:0;}
static void disasm_output(char ch,void *arg){disasm_context *c=arg;if(c->used<sizeof(c->text)-1)c->text[c->used++]=ch;}
cJSON *debugger_state(uint16_t memory_address,uint16_t disasm_address,bool follow_pc){
 xSemaphoreTake(control_lock,portMAX_DELAY);
 uint8_t status,raw[32],brk[3],memory[256];esp_err_t e=machine_get(CONTROL,&status);
 if(e==ESP_OK)e=machine_set(CONTROL,8);
 if(e==ESP_OK)e=machine_read(SNAPSHOT,raw,32);
 if(e==ESP_OK)e=machine_read(BREAK_PC,brk,3);
 if(e==ESP_OK)e=cpu_read(memory_address,memory,sizeof(memory));
 uint16_t registers[16];for(unsigned i=0;e==ESP_OK&&i<16;i++)registers[i]=raw[i*2]|(raw[i*2+1]<<8);
 if(follow_pc&&e==ESP_OK)disasm_address=registers[0];
 disasm_context c={0};if(e==ESP_OK)e=cpu_read(disasm_address,c.data,sizeof(c.data));
 if(e!=ESP_OK){xSemaphoreGive(control_lock);return NULL;}
 cJSON *j=cJSON_CreateObject(),*regs=cJSON_CreateObject(),*lines=cJSON_CreateArray();
 if(!j||!regs||!lines){cJSON_Delete(j);cJSON_Delete(regs);cJSON_Delete(lines);xSemaphoreGive(control_lock);return NULL;}
 const char *names[]={"PC","SP","AF","BC","DE","HL","IX","IY","AF2","BC2","DE2","HL2","IR","INT","OPCODE","HALT"};
 for(unsigned i=0;i<16;i++)cJSON_AddNumberToObject(regs,names[i],registers[i]);
 cJSON_AddItemToObject(j,"registers",regs);cJSON_AddBoolToObject(j,"paused",status&2);
 cJSON_AddBoolToObject(j,"running",status&1);cJSON_AddNumberToObject(j,"breakpoint",brk[0]|(brk[1]<<8));cJSON_AddBoolToObject(j,"break_enabled",brk[2]&1);
 char hex[513];for(unsigned i=0;i<256;i++)snprintf(hex+i*2,3,"%02X",memory[i]);
 cJSON_AddNumberToObject(j,"memory_address",memory_address);cJSON_AddStringToObject(j,"memory",hex);
 uint16_t pc=disasm_address;
 for(unsigned i=0;i<24&&c.pos<sizeof(c.data)-8;i++){
  size_t start=c.pos;c.used=0;uint16_t next=z80dasm_op(pc,disasm_input,disasm_output,&c);c.text[c.used]=0;
  char bytes[64]={0};size_t chars=0;
  for(size_t n=start;n<c.pos&&chars+4<sizeof(bytes);n++)chars+=snprintf(bytes+chars,sizeof(bytes)-chars,"%02X ",c.data[n]);
  cJSON *line=cJSON_CreateObject();cJSON_AddNumberToObject(line,"address",pc);
  cJSON_AddStringToObject(line,"bytes",bytes);cJSON_AddStringToObject(line,"text",c.text);cJSON_AddItemToArray(lines,line);pc=next;
 }
 cJSON_AddItemToObject(j,"disassembly",lines);xSemaphoreGive(control_lock);return j;
}
esp_err_t debugger_poke(uint16_t address,const uint8_t *bytes,size_t size){
 if(address<0x3c00||size>256||(uint32_t)address+size>0xc000)return ESP_ERR_INVALID_ARG;
 xSemaphoreTake(control_lock,portMAX_DELAY);tape_stop();esp_err_t e=paused();
 if(e==ESP_OK)e=machine_write(address,bytes,size);
 xSemaphoreGive(control_lock);return e;
}
static int program_write(uint16_t address,const uint8_t *data,size_t size,void *context){
 (void)context;uint8_t check[256];
 if(machine_write(address,data,size)!=ESP_OK||machine_read(address,check,size)!=ESP_OK)return -1;
 return memcmp(data,check,size)?-1:0;
}
esp_err_t debugger_fast_load(const char *name,char *message,size_t capacity){
 char path[80];if(!storage_path(name,path,sizeof(path)))return ESP_ERR_INVALID_ARG;
 const char *ext=strrchr(name,'.');bool cmd=ext&&(!strcasecmp(ext,".cmd"));
 if(!cmd&&(!ext||strcasecmp(ext,".cas")))return ESP_ERR_NOT_SUPPORTED;
 FILE *f=fopen(path,"rb");if(!f)return ESP_ERR_NOT_FOUND;
 uint16_t entry;size_t total;program_result result=program_read(f,cmd,NULL,NULL,&entry,&total);
 esp_err_t e=result==PROGRAM_OK?ESP_OK:ESP_ERR_INVALID_ARG;
 if(e!=ESP_OK){fclose(f);return e;}
 xSemaphoreTake(control_lock,portMAX_DELAY);tape_stop();keyboard_clear();e=paused();
 if(e==ESP_OK)e=machine_set(REG_RUN,0);
 if(e==ESP_OK)e=machine_set(BREAK_ENABLE,0);
 if(e==ESP_OK){rewind(f);e=program_read(f,cmd,program_write,NULL,&entry,&total)==PROGRAM_OK?ESP_OK:ESP_FAIL;}
 if(e==ESP_OK)e=set_word(BOOT_PC,entry);
 if(e==ESP_OK)e=set_word(BOOT_SP,0xbff0);
 if(e==ESP_OK)e=machine_set(REG_RUN,1);
 if(e==ESP_OK)e=machine_set(CONTROL,2);
 xSemaphoreGive(control_lock);fclose(f);
 if(e==ESP_OK)snprintf(message,capacity,"Instant loaded %u bytes; entry %04X",(unsigned)total,entry);
 return e;
}
