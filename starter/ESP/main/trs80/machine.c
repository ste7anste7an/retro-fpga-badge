#include "machine.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
static spi_device_handle_t fpga;
static SemaphoreHandle_t lock;
extern const uint8_t rom_start[] asm("_binary_model1_level2_bin_start");
extern const uint8_t rom_end[] asm("_binary_model1_level2_bin_end");
void machine_init(void) {
 lock=xSemaphoreCreateMutex();configASSERT(lock);
 spi_bus_config_t bus={.mosi_io_num=11,.miso_io_num=13,.sclk_io_num=12,
  .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=132};
 ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
 spi_device_interface_config_t dev={.clock_speed_hz=500000,.mode=0,.spics_io_num=10,.queue_size=1,
  .cs_ena_pretrans=2,.cs_ena_posttrans=2};
 ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&fpga));
}
static esp_err_t access_mem(bool write,uint16_t addr,void *data,size_t size) {
 uint8_t tx[132],rx[132];uint8_t *p=data;
 while(size) {
  size_t n=size>128 ? 128:size;
  memset(tx,0,n+4);tx[0]=write?2:1;tx[1]=addr>>8;tx[2]=addr;
  if(write) memcpy(tx+4,p,n);
  spi_transaction_t t={.length=(n+4)*8,.tx_buffer=tx,.rx_buffer=rx};
  xSemaphoreTake(lock,portMAX_DELAY);
  esp_err_t e=spi_device_transmit(fpga,&t);
  xSemaphoreGive(lock);
  if(e!=ESP_OK) return e;
  if(!write) memcpy(p,rx+4,n);
  p+=n;size-=n;
  if(addr!=REG_PLAY && addr!=REG_RECORD && addr!=0xf041) addr+=n;
 }
 return ESP_OK;
}
esp_err_t machine_read(uint16_t a,void *p,size_t n){return access_mem(false,a,p,n);}
esp_err_t machine_write(uint16_t a,const void *p,size_t n){return access_mem(true,a,(void*)p,n);}
esp_err_t machine_set(uint16_t a,uint8_t v){return machine_write(a,&v,1);}
esp_err_t machine_get(uint16_t a,uint8_t *v){return machine_read(a,v,1);}
void machine_boot(void) {
 ESP_ERROR_CHECK(machine_set(REG_RUN,0));
 const uint8_t boot[]={0,0,0xff,0xff};
 uint8_t version=0;ESP_ERROR_CHECK(machine_get(0xf003,&version));
 if(version<3){ESP_LOGE("trs80","FPGA audio protocol v3 required; rebuild bitstream");abort();}
 ESP_ERROR_CHECK(machine_write(0xf052,boot,sizeof(boot)));
 ESP_ERROR_CHECK(machine_set(0xf058,0));
 uint8_t id=0;ESP_ERROR_CHECK(machine_get(REG_ID,&id));
 if(id!=0x81){ESP_LOGE("trs80","FPGA protocol ID %02x, expected 81",id);abort();}
 configASSERT(rom_end-rom_start==12288);
 const uint8_t *image=rom_start;uint8_t *uploaded=NULL;
 FILE *file=fopen("/tapes/model1-level2.rom","rb");
 if(file){
  uploaded=malloc(12288);
  if(uploaded&&fread(uploaded,1,12288,file)==12288&&fgetc(file)==EOF){image=uploaded;ESP_LOGI("trs80","Using uploaded system ROM");}
  else {free(uploaded);uploaded=NULL;ESP_LOGW("trs80","Invalid system ROM; using setup monitor");}
  fclose(file);
 }
 ESP_ERROR_CHECK(machine_write(0,image,12288));
 uint8_t check[128];
 for(size_t p=0;p<12288;p+=sizeof(check)){
  ESP_ERROR_CHECK(machine_read(p,check,sizeof(check)));
  if(memcmp(check,image+p,sizeof(check))){ESP_LOGE("trs80","ROM verify failed at %u",(unsigned)p);abort();}
 }
 free(uploaded);
 uint8_t zeros[128]={0},blank[128];memset(blank,32,sizeof(blank));
 for(unsigned a=0x4000;a<0xc000;a+=128) ESP_ERROR_CHECK(machine_write(a,zeros,128));
 for(unsigned a=0x3c00;a<0x4000;a+=128) ESP_ERROR_CHECK(machine_write(a,blank,128));
 ESP_ERROR_CHECK(machine_write(REG_KEYS,zeros,8));
 ESP_ERROR_CHECK(machine_set(REG_TAPE_RESET,1));
 ESP_ERROR_CHECK(machine_set(REG_RUN,1));
}
