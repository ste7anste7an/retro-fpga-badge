#include "machine.h"
#include "settings.h"
#include "codec.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
static QueueHandle_t queue;
static SemaphoreHandle_t lock;
static uint8_t transient[8],physical[8],web_rows[8],gamepad_rows[8];
static TickType_t web_seen;
static bool web_active;
static bool down[512];
static bool release_code,extended;
static void publish(void){uint8_t rows[8];for(unsigned i=0;i<8;i++)rows[i]=transient[i]|physical[i]|web_rows[i]|gamepad_rows[i];ESP_ERROR_CHECK(machine_write(REG_KEYS,rows,8));}
void keyboard_gamepad_set(const uint8_t rows[8]){xSemaphoreTake(lock,portMAX_DELAY);memcpy(gamepad_rows,rows,8);publish();xSemaphoreGive(lock);}
void keyboard_web_set(const uint8_t rows[8]){
 xSemaphoreTake(lock,portMAX_DELAY);memcpy(web_rows,rows,8);
 web_seen=xTaskGetTickCount();web_active=false;
 for(unsigned i=0;i<8;i++)web_active|=web_rows[i]!=0;
 publish();xSemaphoreGive(lock);
}
bool keyboard_send(uint8_t c){return queue && xQueueSend(queue,&c,0)==pdTRUE;}
void keyboard_clear(void){
 xSemaphoreTake(lock,portMAX_DELAY);memset(transient,0,8);memset(physical,0,8);memset(down,0,sizeof(down));
 memset(web_rows,0,8);memset(gamepad_rows,0,8);web_active=false;
 release_code=false;extended=false;xQueueReset(queue);publish();xSemaphoreGive(lock);
}
static void typed_task(void *arg){
 (void)arg;uint8_t c,rows[8];
 while(1){
  xQueueReceive(queue,&c,portMAX_DELAY);
  if(!trs80_key(c,rows))continue;
  xSemaphoreTake(lock,portMAX_DELAY);memcpy(transient,rows,8);publish();xSemaphoreGive(lock);
  vTaskDelay(pdMS_TO_TICKS(60));
  xSemaphoreTake(lock,portMAX_DELAY);memset(transient,0,8);publish();xSemaphoreGive(lock);
  vTaskDelay(pdMS_TO_TICKS(60));
 }
}
static uint8_t ascii_for(unsigned scan,bool shift){
 static const uint8_t letters[][2]={
 {0x1c,'A'},{0x32,'B'},{0x21,'C'},{0x23,'D'},{0x24,'E'},{0x2b,'F'},{0x34,'G'},
 {0x33,'H'},{0x43,'I'},{0x3b,'J'},{0x42,'K'},{0x4b,'L'},{0x3a,'M'},{0x31,'N'},
 {0x44,'O'},{0x4d,'P'},{0x15,'Q'},{0x2d,'R'},{0x1b,'S'},{0x2c,'T'},{0x3c,'U'},
 {0x2a,'V'},{0x1d,'W'},{0x22,'X'},{0x35,'Y'},{0x1a,'Z'}};
 for(unsigned i=0;i<sizeof(letters)/sizeof(letters[0]);i++)if(scan==letters[i][0])return letters[i][1];
 static const uint8_t nums[]={0x45,0x16,0x1e,0x26,0x25,0x2e,0x36,0x3d,0x3e,0x46};
 const char *sh=")!@#$%^&*(";
 for(unsigned i=0;i<10;i++)if(scan==nums[i])return shift?sh[i]:'0'+i;
 switch(scan){
 case 0x5a:return 13;case 0x66:return 8;case 0x29:return ' ';case 0x76:return 3;
 case 0x4e:return shift?'_':'-';case 0x55:return shift?'+':'=';
 case 0x4c:return shift?':':';';case 0x52:return shift?'"':'\'';
 case 0x41:return shift?'<':',';case 0x49:return shift?'>':'.';case 0x4a:return shift?'?':'/';
 case 0x54:return '@';default:return 0;
 }
}
static void rebuild(void){
 memset(physical,0,8);bool shift=down[0x12]||down[0x59];
 for(unsigned i=0;i<256;i++)if(down[i]){
  uint8_t rows[8],c=ascii_for(i,shift);
  if(c && trs80_key(c,rows))for(unsigned r=0;r<8;r++)physical[r]|=rows[r];
 }
 if(down[0x175])physical[6]|=8;
 if(down[0x172])physical[6]|=16;
 if(down[0x16b])physical[6]|=32;
 if(down[0x174])physical[6]|=64;
 if(down[0x16c])physical[6]|=2;
 publish();
}
static void ps2_task(void *arg){
 (void)arg;
 while(1){
  // Release browser keys if its tab or Wi-Fi disappears. PS/2 stays independent.
  xSemaphoreTake(lock,portMAX_DELAY);
  if(web_active && xTaskGetTickCount()-web_seen>=pdMS_TO_TICKS(1000)){
   memset(web_rows,0,8);web_active=false;publish();
  }
  xSemaphoreGive(lock);
  uint8_t count,error;ESP_ERROR_CHECK(machine_get(0xf040,&count));
  ESP_ERROR_CHECK(machine_get(0xf042,&error));
  if(error){
   xSemaphoreTake(lock,portMAX_DELAY);memset(down,0,sizeof(down));
   memset(physical,0,8);release_code=false;extended=false;publish();xSemaphoreGive(lock);
   ESP_ERROR_CHECK(machine_set(0xf042,1));
  }
  if(count){
   uint8_t codes[16];if(count>16)count=16;ESP_ERROR_CHECK(machine_read(0xf041,codes,count));
   xSemaphoreTake(lock,portMAX_DELAY);
   for(unsigned i=0;i<count;i++){
    uint8_t c=codes[i];if(c==0xe0){extended=true;continue;}if(c==0xf0){release_code=true;continue;}
    if(c==0xaa){memset(down,0,sizeof(down));}
    else if(c!=0xfa&&c!=0xfe&&c!=0xe1)down[c+(extended?256:0)]=!release_code;
    release_code=false;extended=false;
   }
   rebuild();xSemaphoreGive(lock);
  }
  vTaskDelay(pdMS_TO_TICKS(10));
 }
}
void keyboard_init(void){
 queue=xQueueCreate(512,1);lock=xSemaphoreCreateMutex();configASSERT(queue&&lock);
 configASSERT(xTaskCreate(typed_task,"typed_keys",3072,NULL,5,NULL)==pdPASS);
 configASSERT(xTaskCreate(ps2_task,"ps2_keys",3072,NULL,5,NULL)==pdPASS);
}
