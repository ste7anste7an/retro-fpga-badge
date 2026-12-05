#include "machine.h"
#include "codec.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
static SemaphoreHandle_t lock;
static FILE *playing;
static char record_name[64];
static uint8_t *recording;
static size_t recorded;
static unsigned leader;
static cas_encoder encoder;
static cas_decoder decoder;
static bool record_edges,play_eof,play_started,record_full;
static char message[96]="Stopped";
bool storage_path(const char *name,char *out,size_t cap){
 if(!name||!name[0]||strlen(name)>48||name[0]=='.')return false;
#ifdef EMULATOR_LAUNCHER
 // Game Boy cartridges share the partition but belong to its own library.
 const char *ext=strrchr(name,'.');
 if(ext&&!strcasecmp(ext,".gb"))return false;
#endif
 for(const char *p=name;*p;p++)if(!isalnum((unsigned char)*p)&&*p!='_'&&*p!='-'&&*p!='.')return false;
 return snprintf(out,cap,"/tapes/%s",name)<(int)cap;
}
static void ensure_lock(void){if(!lock){lock=xSemaphoreCreateMutex();configASSERT(lock);}}
static void append(uint8_t byte){
 if(recorded<65536)recording[recorded++]=byte;
 else {record_full=true;snprintf(message,sizeof(message),"Error: recording exceeds 64 KiB");}
}
void tape_message(char *out,size_t capacity){
 ensure_lock();xSemaphoreTake(lock,portMAX_DELAY);snprintf(out,capacity,"%s",message);xSemaphoreGive(lock);
}
static void stop_locked(void){
 snprintf(message,sizeof(message),"Stopped");
 if(playing){fclose(playing);playing=NULL;}
 if(recording){
  // The final bit has no following clock edge; finish it on manual stop.
  uint8_t byte;
  if(record_edges && decoder.synced && cas_decode(&decoder,decoder.half?1000:2000,&byte))append(byte);
  if(decoder.synced && !record_full){
   char path[80],temp[88];storage_path(record_name,path,sizeof(path));snprintf(temp,sizeof(temp),"%s.part",path);
   FILE *f=fopen(temp,"wb");bool ok=f && fwrite(recording,1,recorded,f)==recorded;
   if(f && fclose(f)!=0)ok=false;
   if(ok && rename(temp,path)==0){
    snprintf(message,sizeof(message),"Saved %u bytes: %.48s",(unsigned)recorded,record_name);
    ESP_LOGI("tape","%s",message);
   }
   else {remove(temp);snprintf(message,sizeof(message),"Error: save failed; previous file retained");ESP_LOGE("tape","%s",message);}
  }else {
   snprintf(message,sizeof(message),"%s",record_full?"Error: recording exceeds 64 KiB":"Error: no cassette sync received; nothing saved");
   ESP_LOGW("tape","%s",message);
  }
  free(recording);recording=NULL;
 }
 ESP_ERROR_CHECK(machine_set(REG_TAPE_RESET,1));
}
void tape_stop(void){ensure_lock();xSemaphoreTake(lock,portMAX_DELAY);stop_locked();xSemaphoreGive(lock);}
esp_err_t tape_play(const char *name){
 char path[80];if(!storage_path(name,path,sizeof(path)))return ESP_ERR_INVALID_ARG;
 FILE *f=fopen(path,"rb");if(!f)return ESP_ERR_NOT_FOUND;
 int c;do{c=fgetc(f);}while(c==0);
 if(c!=0xa5){fclose(f);return ESP_ERR_INVALID_ARG;}rewind(f);
 ensure_lock();xSemaphoreTake(lock,portMAX_DELAY);stop_locked();
 snprintf(message,sizeof(message),"Playing %.48s",name);
 playing=f;leader=256;encoder=(cas_encoder){0};play_eof=false;play_started=false;
 xSemaphoreGive(lock);return ESP_OK;
}
esp_err_t tape_record(const char *name){
 char path[80];if(!storage_path(name,path,sizeof(path)))return ESP_ERR_INVALID_ARG;
 uint8_t *buf=calloc(65536,1);if(!buf)return ESP_ERR_NO_MEM;
 ensure_lock();xSemaphoreTake(lock,portMAX_DELAY);stop_locked();
 recording=buf;recorded=256;decoder=(cas_decoder){0};record_edges=false;record_full=false;
 snprintf(message,sizeof(message),"Recording %.48s",name);
 snprintf(record_name,sizeof(record_name),"%s",name);
 xSemaphoreGive(lock);return ESP_OK;
}
void tape_task(void *arg){
 (void)arg;ensure_lock();
 while(1){
  xSemaphoreTake(lock,portMAX_DELAY);
  if(playing){
   uint8_t free_events,status;ESP_ERROR_CHECK(machine_get(REG_PLAY_FREE,&free_events));
   ESP_ERROR_CHECK(machine_get(REG_TAPE_STATUS,&status));
   if(status&16)play_started=true;
   if(play_started && (status&2) && !play_eof){
    snprintf(message,sizeof(message),"Error: tape underrun; restart CLOAD");
    ESP_LOGE("tape","%s",message);fclose(playing);playing=NULL;
   }
   while(playing && !play_eof && free_events>=16){
    int c=leader ? (leader--,0):fgetc(playing);
    if(c==EOF){play_eof=true;break;}
    uint16_t events[16];uint8_t bytes[32];size_t n=cas_encode(&encoder,(uint8_t)c,events);
    for(size_t i=0;i<n;i++){bytes[2*i]=events[i];bytes[2*i+1]=events[i]>>8;}
    ESP_ERROR_CHECK(machine_write(REG_PLAY,bytes,n*2));free_events-=n;
   }
   if(playing && play_eof && free_events==64 && !(status&8)){
    fclose(playing);playing=NULL;snprintf(message,sizeof(message),"Playback finished");ESP_LOGI("tape","%s",message);
   }
  }
  if(recording){
   uint8_t count,status;ESP_ERROR_CHECK(machine_get(REG_REC_COUNT,&count));
   ESP_ERROR_CHECK(machine_get(REG_TAPE_STATUS,&status));
   if(status&4){snprintf(message,sizeof(message),"Error: cassette capture overflow");ESP_LOGE("tape","%s",message);free(recording);recording=NULL;}
   for(unsigned i=0;recording && i<count;i++){
    uint8_t b[2],byte;ESP_ERROR_CHECK(machine_read(REG_RECORD,b,2));record_edges=true;
    if(cas_decode(&decoder,(uint16_t)(b[0]|(b[1]<<8)),&byte))append(byte);
   }
  }
  xSemaphoreGive(lock);vTaskDelay(pdMS_TO_TICKS(5));
 }
}
