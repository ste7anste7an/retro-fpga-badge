#include "frame.h"
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static SemaphoreHandle_t lock;
static uint8_t *cached;
static int64_t refreshed;
static bool valid;
void gb_frame_init(void){lock=xSemaphoreCreateMutex();cached=calloc(GB_SCREEN_PACKET_BYTES,1);configASSERT(lock&&cached);}
void gb_frame_invalidate(void){xSemaphoreTake(lock,portMAX_DELAY);valid=false;xSemaphoreGive(lock);}
esp_err_t gb_frame_copy(uint8_t out[GB_SCREEN_PACKET_BYTES]){
 xSemaphoreTake(lock,portMAX_DELAY);
 int64_t now=esp_timer_get_time();esp_err_t e=ESP_OK;
 if(!valid||now-refreshed>=50000){
  valid=false;
  e=machine_get(0xf006,cached);
  if(e==ESP_OK)e=machine_get(0xf001,cached+1);
  if(e==ESP_OK)e=machine_read(0xa000,cached+2,GB_FRAME_BYTES);
  if(e==ESP_OK){refreshed=now;valid=true;}
 }
 if(e==ESP_OK)memcpy(out,cached,GB_SCREEN_PACKET_BYTES);
 xSemaphoreGive(lock);return e;
}
