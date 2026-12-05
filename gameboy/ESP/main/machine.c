#include "machine.h"
#include "frame.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs.h"
static spi_device_handle_t spi;
static SemaphoreHandle_t bus_lock,key_lock;
static uint8_t browser=0,physical=0,gamepad=0;static TickType_t last_web;
static char selected[49]="Built-in demo";
extern const uint8_t demo_start[] asm("_binary_demo_gb_start");
extern const uint8_t demo_end[] asm("_binary_demo_gb_end");
void machine_init(void){
 gb_frame_init();
 bus_lock=xSemaphoreCreateMutex();key_lock=xSemaphoreCreateMutex();configASSERT(bus_lock&&key_lock);
 spi_bus_config_t b={.mosi_io_num=11,.miso_io_num=13,.sclk_io_num=12,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=132};
 ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&b,SPI_DMA_CH_AUTO));
 spi_device_interface_config_t d={.clock_speed_hz=2000000,.mode=0,.spics_io_num=10,.queue_size=1,.cs_ena_pretrans=2,.cs_ena_posttrans=2};
 ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&d,&spi));
 uint8_t id=0,version=0;ESP_ERROR_CHECK(machine_get(0xf003,&id));ESP_ERROR_CHECK(machine_get(0xf004,&version));
 if(id!=0x47||version!=1){ESP_LOGE("gameboy","Wrong FPGA ID/version: %02X/%u",id,version);abort();}
}
static esp_err_t access_mem(bool write,uint16_t a,void *data,size_t size){
 uint8_t *p=data,tx[132],rx[132];
 while(size){size_t n=size>128?128:size;memset(tx,0,n+4);tx[0]=write?2:1;tx[1]=a>>8;tx[2]=a;if(write)memcpy(tx+4,p,n);
  spi_transaction_t t={.length=(n+4)*8,.tx_buffer=tx,.rx_buffer=rx};
  xSemaphoreTake(bus_lock,portMAX_DELAY);esp_err_t e=spi_device_transmit(spi,&t);xSemaphoreGive(bus_lock);
  if(e!=ESP_OK)return e;
  if(!write)memcpy(p,rx+4,n);
  p+=n;size-=n;if(a!=0xf041)a+=n;
 }return ESP_OK;
}
esp_err_t machine_read(uint16_t a,void *p,size_t n){return access_mem(false,a,p,n);}
esp_err_t machine_write(uint16_t a,const void *p,size_t n){return access_mem(true,a,(void*)p,n);}
esp_err_t machine_set(uint16_t a,uint8_t v){return machine_write(a,&v,1);}
esp_err_t machine_get(uint16_t a,uint8_t *v){return machine_read(a,v,1);}
bool rom_path(const char *name,char *path,size_t size){
 if(!name||!name[0]||strlen(name)>48||name[0]=='.')return false;
 const char *ext=strrchr(name,'.');if(!ext||strcasecmp(ext,".gb"))return false;
 for(const char *s=name;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='.'&&*s!='_'&&*s!='-')return false;
 return snprintf(path,size,"/tapes/%s",name)<(int)size;
}
static bool header_valid(const uint8_t *h,size_t size){
 if(size!=16384&&size!=32768)return false;
 if(h[0x147]!=0||h[0x148]!=0||h[0x149]!=0||h[0x143]==0xc0)return false;
 unsigned check=0;for(unsigned i=0x134;i<=0x14c;i++)check=(check-h[i]-1)&255;
 return check==h[0x14d];
}
bool rom_validate_file(const char *path){
 FILE *f=fopen(path,"rb");if(!f)return false;fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
 uint8_t h[0x150];bool ok=fread(h,1,sizeof(h),f)==sizeof(h)&&size>=0&&header_valid(h,size);fclose(f);return ok;
}
static esp_err_t load_image(FILE *file,const uint8_t *image,size_t size){
 gb_frame_invalidate();
 esp_err_t e=machine_set(0xf000,0);if(e!=ESP_OK)return e;
 uint8_t b[128],check[128];
 for(size_t a=0;a<32768;a+=128){
  memset(b,255,sizeof(b));size_t n=a<size?(size-a>128?128:size-a):0;
  if(file){if(n&&fread(b,1,n,file)!=n)return ESP_FAIL;}else if(n)memcpy(b,image+a,n);
  e=machine_write(a,b,128);if(e!=ESP_OK)return e;e=machine_read(a,check,128);if(e!=ESP_OK)return e;
  if(memcmp(b,check,128)){ESP_LOGE("gameboy","Cartridge SPI readback failed at %u",(unsigned)a);return ESP_FAIL;}
 }
 ESP_LOGI("gameboy","Cartridge loaded and SPI-verified (%u bytes)",(unsigned)size);
 return machine_set(0xf000,1);
}
esp_err_t game_demo(void){
 configASSERT(demo_end-demo_start==32768);esp_err_t e=load_image(NULL,demo_start,32768);
 if(e==ESP_OK){
  snprintf(selected,sizeof(selected),"Built-in demo");
  nvs_handle_t n;if(nvs_open("gameboy",NVS_READWRITE,&n)==ESP_OK){if(nvs_erase_key(n,"last_rom")==ESP_OK)nvs_commit(n);nvs_close(n);}
 }
 return e;
}
esp_err_t game_load(const char *name){
 char path[80];if(!rom_path(name,path,sizeof(path))||!rom_validate_file(path))return ESP_ERR_INVALID_ARG;
 FILE *f=fopen(path,"rb");if(!f)return ESP_FAIL;fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
 esp_err_t e=load_image(f,NULL,size);fclose(f);
 if(e==ESP_OK){snprintf(selected,sizeof(selected),"%s",name);nvs_handle_t n;if(nvs_open("gameboy",NVS_READWRITE,&n)==ESP_OK){nvs_set_str(n,"last_rom",name);nvs_commit(n);nvs_close(n);}}
 return e;
}
esp_err_t game_reset(void){gb_frame_invalidate();esp_err_t e=machine_set(0xf000,0);vTaskDelay(pdMS_TO_TICKS(2));return e==ESP_OK?machine_set(0xf000,1):e;}
const char *game_name(void){return selected;}
static void publish_keys(void){ESP_ERROR_CHECK(machine_set(0xf002,browser|physical|gamepad));}
void gamepad_keys(uint8_t k){xSemaphoreTake(key_lock,portMAX_DELAY);gamepad=k;publish_keys();xSemaphoreGive(key_lock);}
void web_keys(uint8_t k){xSemaphoreTake(key_lock,portMAX_DELAY);browser=k;last_web=xTaskGetTickCount();publish_keys();xSemaphoreGive(key_lock);}
void keyboard_task(void *arg){
 (void)arg;bool down[512]={0},extended=false,release=false;
 const unsigned scans[]={0x174,0x16b,0x175,0x172,0x1a,0x22,0x12,0x5a};
 while(1){
  uint8_t count=0,error=0;ESP_ERROR_CHECK(machine_get(0xf040,&count));ESP_ERROR_CHECK(machine_get(0xf042,&error));
  xSemaphoreTake(key_lock,portMAX_DELAY);
  if(browser&&xTaskGetTickCount()-last_web>=pdMS_TO_TICKS(1000)){browser=0;publish_keys();}
  if(error){memset(down,0,sizeof(down));physical=0;extended=release=false;publish_keys();ESP_ERROR_CHECK(machine_set(0xf042,1));}
  if(count){if(count>16)count=16;uint8_t codes[16];ESP_ERROR_CHECK(machine_read(0xf041,codes,count));
   for(unsigned i=0;i<count;i++){uint8_t c=codes[i];if(c==0xe0){extended=true;continue;}if(c==0xf0){release=true;continue;}
    if(c==0xaa)memset(down,0,sizeof(down));else if(c!=0xfa&&c!=0xfe&&c!=0xe1)down[c+(extended?256:0)]=!release;
    extended=release=false;
   }
   physical=0;for(unsigned i=0;i<8;i++)if(down[scans[i]])physical|=1u<<i;if(down[0x59])physical|=64;publish_keys();
  }
  xSemaphoreGive(key_lock);vTaskDelay(pdMS_TO_TICKS(10));
 }
}
