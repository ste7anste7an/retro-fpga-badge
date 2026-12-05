#include "frame.h"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
static atomic_llong now;
static unsigned generation,reads;
static bool fail_next;
int64_t esp_timer_get_time(void){return atomic_load(&now);}
esp_err_t machine_get(uint16_t a,uint8_t *v){
 if(a==0xf006)*v=++generation;
 else {assert(a==0xf001);*v=3;}
 return ESP_OK;
}
esp_err_t machine_read(uint16_t a,void *data,size_t size){
 assert(a==0xa000&&size==5760);reads++;
 if(fail_next){fail_next=false;memset(data,0xff,size);return ESP_FAIL;}
 memset(data,generation&255,size);return ESP_OK;
}
static void consistent(const uint8_t *p){assert(p[1]==3);for(unsigned i=2;i<GB_SCREEN_PACKET_BYTES;i++)assert(p[i]==p[0]);}
static void *consumer(void *unused){
 (void)unused;uint8_t packet[GB_SCREEN_PACKET_BYTES];
 for(unsigned i=0;i<1000;i++){atomic_fetch_add(&now,1000);assert(gb_frame_copy(packet)==ESP_OK);consistent(packet);}
 return NULL;
}
int main(void){
 gb_frame_init();uint8_t packet[GB_SCREEN_PACKET_BYTES];
 assert(gb_frame_copy(packet)==ESP_OK);consistent(packet);assert(reads==1);
 for(unsigned i=0;i<20;i++)assert(gb_frame_copy(packet)==ESP_OK);
 assert(reads==1);atomic_store(&now,49999);assert(gb_frame_copy(packet)==ESP_OK&&reads==1);
 atomic_store(&now,50000);assert(gb_frame_copy(packet)==ESP_OK&&reads==2);
 gb_frame_invalidate();assert(gb_frame_copy(packet)==ESP_OK&&reads==3);
 gb_frame_invalidate();fail_next=true;memset(packet,0x55,sizeof(packet));assert(gb_frame_copy(packet)==ESP_FAIL);
 for(unsigned i=0;i<sizeof(packet);i++)assert(packet[i]==0x55);
 assert(gb_frame_copy(packet)==ESP_OK);consistent(packet);
 pthread_t tft,web;assert(!pthread_create(&tft,NULL,consumer,NULL));assert(!pthread_create(&web,NULL,consumer,NULL));
 pthread_join(tft,NULL);pthread_join(web,NULL);assert(reads<60);
 printf("Game Boy shared screen: refresh age, invalidation, failed-read retry and concurrent TFT/web snapshots: PASS (%u SPI frame reads for 2000 concurrent copies)\n",reads);
}
