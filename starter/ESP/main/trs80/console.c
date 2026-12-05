#include "machine.h"
#include "settings.h"
#include "debugger.h"
#include "codec.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <dirent.h>
#include <sys/stat.h>
#include "sdkconfig.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#define CONSOLE UART_NUM_1
static void say(const char *fmt,...){char b[256];va_list ap;va_start(ap,fmt);vsnprintf(b,sizeof(b),fmt,ap);va_end(ap);uart_write_bytes(CONSOLE,b,strlen(b));}
static void upload_file(const char *name,size_t size){
 char path[80],temp[88];
 if(!storage_path(name,path,sizeof(path))||!size||size>1024*1024){say("ERR name/size\r\n");return;}
 snprintf(temp,sizeof(temp),"%s.part",path);FILE *f=fopen(temp,"wb");
 if(!f){say("ERR open\r\n");return;}
 say("READY\r\n");uint8_t b[256];bool ok=true;
 while(size){size_t n=size>sizeof(b)?sizeof(b):size;int r=uart_read_bytes(CONSOLE,b,n,pdMS_TO_TICKS(10000));
  if(r<=0){ok=false;break;}if(fwrite(b,1,r,f)!=(size_t)r){ok=false;break;}size-=r;
 }
 if(fclose(f)!=0)ok=false;
 if(ok && rename(temp,path)==0)say("OK\r\n");
 else {remove(temp);say("ERR transfer; retry command\r\n");}
}
static void execute(char *line){
 char *save,*cmd=strtok_r(line," \t",&save),*name=strtok_r(NULL," \t",&save);
 if(!cmd)return;
 if(!strcmp(cmd,"help")){
  say("help | ls | put NAME SIZE | get NAME | rm NAME\r\nplay NAME | record NAME | stop | reset\r\nCtrl-] enters command mode. Other bytes type on the TRS-80.\r\n");
 }else if(!strcmp(cmd,"ls")){
  DIR *d=opendir("/tapes");if(!d){say("ERR filesystem\r\n");return;}
  struct dirent *e;while((e=readdir(d)))say("%s\r\n",e->d_name);closedir(d);say("OK\r\n");
 }else if(!strcmp(cmd,"put")){
  char *n=strtok_r(NULL," \t",&save),*end=NULL;unsigned long size=n?strtoul(n,&end,10):0;
  if(!n||!*n||*end){say("ERR size\r\n");return;}upload_file(name,size);
 }else if(!strcmp(cmd,"get")||!strcmp(cmd,"rm")){
  char path[80];if(!storage_path(name,path,sizeof(path))){say("ERR name\r\n");return;}
  if(!strcmp(cmd,"rm")){say(remove(path)==0?"OK\r\n":"ERR remove\r\n");return;}
  FILE *f=fopen(path,"rb");if(!f){say("ERR open\r\n");return;}
  fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);say("DATA %ld\r\n",size);
  uint8_t b[256];size_t n;while((n=fread(b,1,sizeof(b),f)))uart_write_bytes(CONSOLE,b,n);fclose(f);say("\r\nOK\r\n");
 }else if(!strcmp(cmd,"play"))say("%s\r\n",tape_play(name)==ESP_OK?"OK: tape ready; type CLOAD on TRS-80":"ERR tape");
 else if(!strcmp(cmd,"record"))say("%s\r\n",tape_record(name)==ESP_OK?"OK: recording armed; type CSAVE on TRS-80":"ERR recording");
 else if(!strcmp(cmd,"stop")){tape_stop();say("OK\r\n");}
 else if(!strcmp(cmd,"reset")){ESP_ERROR_CHECK(debugger_control("reset",0,false));say("OK\r\n");}
 else say("ERR unknown command\r\n");
}
void console_task(void *arg){
 (void)arg;uart_config_t cfg={.baud_rate=115200,.data_bits=UART_DATA_8_BITS,
  .parity=UART_PARITY_DISABLE,.stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
 ESP_ERROR_CHECK(uart_param_config(CONSOLE,&cfg));
 ESP_ERROR_CHECK(uart_set_pin(CONSOLE,CONFIG_TRS_UART_TX,CONFIG_TRS_UART_RX,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE));
 ESP_ERROR_CHECK(uart_driver_install(CONSOLE,4096,4096,0,NULL,0));
 say("\r\nTRS-80 Model I / Level II, UART 115200 8N1\r\nCtrl-] then help for cassette commands. Press Enter at MEMORY SIZE?\r\n");
 bool command_mode=false,discard=false,last_cr=false;char line[128];size_t used=0;
 while(1){
  uint8_t c;if(uart_read_bytes(CONSOLE,&c,1,pdMS_TO_TICKS(100))!=1)continue;
  if(c==29){command_mode=true;used=0;discard=false;say("\r\ntrs80> ");continue;}
  if(command_mode){
   if(c=='\r'||c=='\n'){
    say("\r\n");line[used]=0;if(!discard)execute(line);else say("ERR line too long\r\n");
    command_mode=false;last_cr=c=='\r';
   }else if(c==8||c==127){if(used){--used;say("\b \b");}}
   else if(c>=32&&c<127){if(used<sizeof(line)-1){line[used++]=c;uart_write_bytes(CONSOLE,&c,1);}else discard=true;}
  }else{
   if(c=='\n'&&last_cr){last_cr=false;continue;}last_cr=c=='\r';
   if(!keyboard_send(c))say("\r\nERR keyboard queue full\r\n");
  }
 }
}
