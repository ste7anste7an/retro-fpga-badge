#include "machine.h"
#include "settings.h"
#include "lcd_backlight.h"
#include "codec.h"
#include <string.h>
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static spi_device_handle_t lcd;
static uint16_t *pixels;
static void transfer(const void *p,size_t n){
 spi_transaction_t t={.length=n*8,.tx_buffer=p};
 ESP_ERROR_CHECK(spi_device_polling_transmit(lcd,&t));
}
static void command(uint8_t c,const uint8_t *p,size_t n){
 ESP_ERROR_CHECK(gpio_set_level(settings.dc,0));transfer(&c,1);
 if(n){ESP_ERROR_CHECK(gpio_set_level(settings.dc,1));transfer(p,n);}
}
static void band(unsigned y){
 uint8_t x[]={0,0,1,63},ys[]={y>>8,y,(y+11)>>8,y+11};
 command(0x2a,x,4);command(0x2b,ys,4);command(0x2c,NULL,0);
 ESP_ERROR_CHECK(gpio_set_level(settings.dc,1));transfer(pixels,320*12*2);
}
void display_init(void){
 gpio_config_t io={.pin_bit_mask=(1ULL<<settings.dc)|(1ULL<<settings.rst),.mode=GPIO_MODE_OUTPUT};
 ESP_ERROR_CHECK(gpio_config(&io));
 gpio_set_level(settings.rst,0);vTaskDelay(pdMS_TO_TICKS(20));
 gpio_set_level(settings.rst,1);vTaskDelay(pdMS_TO_TICKS(120));
 spi_bus_config_t bus={.mosi_io_num=settings.mosi,.miso_io_num=-1,.sclk_io_num=settings.sclk,
  .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=7680};
 ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_CH_AUTO));
 spi_device_interface_config_t dev={.clock_speed_hz=CONFIG_TRS_LCD_CLOCK_MHZ*1000000,.mode=0,
  .spics_io_num=settings.cs,.queue_size=1};
 ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST,&dev,&lcd));
 command(0x01,NULL,0);vTaskDelay(pdMS_TO_TICKS(150));
 const uint8_t power1[]={0x23},power2[]={0x10},vcom1[]={0x3e,0x28},vcom2[]={0x86};
 command(0xc0,power1,1);command(0xc1,power2,1);command(0xc5,vcom1,2);command(0xc7,vcom2,1);
 const uint8_t mad[]={settings.madctl},format[]={0x55},frame[]={0,0x18},display[]={8,0x82,0x27};
 command(0x36,mad,1);command(0x3a,format,1);command(0xb1,frame,2);command(0xb6,display,3);
 command(0x11,NULL,0);vTaskDelay(pdMS_TO_TICKS(120));command(0x29,NULL,0);
 pixels=heap_caps_calloc(320*12,2,MALLOC_CAP_DMA);configASSERT(pixels);
 for(unsigned y=0;y<240;y+=12)band(y);
 const int pins[]={settings.sclk,settings.mosi,settings.cs,settings.dc,settings.rst};lcd_backlight_init(pins);
}
void display_task(void *arg){
 (void)arg;uint8_t vram[1024],previous[1024];memset(previous,0xff,sizeof(previous));
 int old_wide=-1;
 while(1){
  uint8_t ff=0;ESP_ERROR_CHECK(machine_read(0x3c00,vram,sizeof(vram)));
  ESP_ERROR_CHECK(machine_get(REG_PORT_FF,&ff));bool wide=(ff&8)!=0;
  for(unsigned row=0;row<16;row++){
   if(old_wide!=(int)wide || memcmp(vram+row*64,previous+row*64,64)){
    trs80_render_row(vram,row,wide,pixels);band(24+row*12);
   }
  }
  memcpy(previous,vram,1024);old_wide=wide;vTaskDelay(pdMS_TO_TICKS(50));
 }
}
