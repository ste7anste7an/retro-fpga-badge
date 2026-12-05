#include "display.h"
#include "settings.h"
#include "lcd_backlight.h"
#include "frame.h"
#include "lcd_render.h"
#include <string.h>
#include <stdlib.h>
#include <stdatomic.h>
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifndef CONFIG_TRS_LCD_CLOCK_MHZ
#define CONFIG_TRS_LCD_CLOCK_MHZ 20
#endif
static spi_device_handle_t lcd;
static _Atomic uint32_t frames_sent;
uint32_t gb_display_frames(void){return atomic_load(&frames_sent);}
static uint8_t *pixels;
static uint8_t *frame;
static void transfer(const void *p,size_t n){spi_transaction_t t={.length=n*8,.tx_buffer=p};ESP_ERROR_CHECK(spi_device_polling_transmit(lcd,&t));}
static void command(uint8_t c,const uint8_t *p,size_t n){
 ESP_ERROR_CHECK(gpio_set_level(settings.dc,0));transfer(&c,1);
 if(n){ESP_ERROR_CHECK(gpio_set_level(settings.dc,1));transfer(p,n);}
}
static void window(unsigned x,unsigned y,unsigned w,unsigned h){
 unsigned end_x=x+w-1,end_y=y+h-1;
 uint8_t xs[]={x>>8,x,end_x>>8,end_x},ys[]={y>>8,y,end_y>>8,end_y};
 command(0x2a,xs,4);command(0x2b,ys,4);command(0x2c,NULL,0);ESP_ERROR_CHECK(gpio_set_level(settings.dc,1));
}
void gb_display_init(void){
 gpio_config_t io={.pin_bit_mask=(1ULL<<settings.dc)|(1ULL<<settings.rst),.mode=GPIO_MODE_OUTPUT};
 ESP_ERROR_CHECK(gpio_config(&io));gpio_set_level(settings.rst,0);vTaskDelay(pdMS_TO_TICKS(20));
 gpio_set_level(settings.rst,1);vTaskDelay(pdMS_TO_TICKS(120));
 // Configuration SPI3 was released after the selected FPGA image was loaded.
 spi_bus_config_t bus={.mosi_io_num=settings.mosi,.miso_io_num=-1,.sclk_io_num=settings.sclk,
  .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2};
 ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_CH_AUTO));
 spi_device_interface_config_t dev={.clock_speed_hz=CONFIG_TRS_LCD_CLOCK_MHZ*1000000,.mode=0,.spics_io_num=settings.cs,.queue_size=1};
 ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST,&dev,&lcd));
 command(0x01,NULL,0);vTaskDelay(pdMS_TO_TICKS(150));
 const uint8_t p1[]={0x23},p2[]={0x10},v1[]={0x3e,0x28},v2[]={0x86};
 command(0xc0,p1,1);command(0xc1,p2,1);command(0xc5,v1,2);command(0xc7,v2,1);
 const uint8_t mad[]={settings.madctl},format[]={0x55},rate[]={0,0x18},mode[]={8,0x82,0x27};
 command(0x36,mad,1);command(0x3a,format,1);command(0xb1,rate,2);command(0xb6,mode,3);
 command(0x11,NULL,0);vTaskDelay(pdMS_TO_TICKS(120));command(0x29,NULL,0);
 frame=malloc(GB_SCREEN_PACKET_BYTES);configASSERT(frame);
 pixels=heap_caps_calloc(GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS,2,MALLOC_CAP_DMA);configASSERT(pixels);
 window(0,0,GB_LCD_WIDTH,GB_LCD_HEIGHT);
 // Black pillars on both sides; keep each DMA transaction within the buffer.
 unsigned remaining=GB_LCD_WIDTH*GB_LCD_HEIGHT*2;
 while(remaining){unsigned n=remaining>GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2?GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2:remaining;transfer(pixels,n);remaining-=n;}
 const int pins[]={settings.sclk,settings.mosi,settings.cs,settings.dc,settings.rst};lcd_backlight_init(pins);
 ESP_LOGI("gameboy","ILI9341 TFT ready: 266x240, SCLK %ld MOSI %ld CS %ld DC %ld RESET %ld MADCTL %02lx",
  (long)settings.sclk,(long)settings.mosi,(long)settings.cs,(long)settings.dc,(long)settings.rst,(unsigned long)settings.madctl);
}
void gb_display_task(void *arg){
 (void)arg;TickType_t wake=xTaskGetTickCount();bool reported=false;
 while(1){
  esp_err_t e=gb_frame_copy(frame);
  if(e==ESP_OK){
   for(unsigned y=0;y<GB_LCD_HEIGHT;y+=GB_LCD_BAND_ROWS){
    gb_lcd_render_band(frame+2,(frame[1]&2)!=0,y,pixels);
    window(GB_LCD_IMAGE_X,y,GB_LCD_IMAGE_WIDTH,GB_LCD_BAND_ROWS);
    transfer(pixels,GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2);
   }
   atomic_fetch_add(&frames_sent,1);
   if(!reported){ESP_LOGI("gameboy","First TFT frame sent (FPGA flags %02x)",frame[1]);reported=true;}
  }else ESP_LOGW("gameboy","TFT framebuffer read failed: %s",esp_err_to_name(e));
  // LCD bandwidth, rather than Wi-Fi polling, sets the TFT refresh rate.
  xTaskDelayUntil(&wake,pdMS_TO_TICKS(80));
 }
}
