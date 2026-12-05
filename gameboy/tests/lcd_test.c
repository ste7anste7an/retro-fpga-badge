#include "lcd_render.h"
#include "settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned expected_pixel(unsigned x,unsigned y){
 // Deliberately use independent coordinate/palette calculations.
 unsigned sx=(x*160)/266,sy=(y*3)/5;
 return (sx+sy*3)%4;
}
int main(void){
 uint8_t frame[5760]={0};
 for(unsigned sy=0;sy<144;sy++)for(unsigned sx=0;sx<160;sx++){
  unsigned i=sy*160+sx;frame[i/4]|=((sx+sy*3)%4)<<((i%4)*2);
 }
 const unsigned rgb[][3]={{155,188,15},{139,172,15},{48,98,48},{15,56,15}};
 uint8_t guarded[GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2+16];
 for(unsigned y=0;y<240;y+=8){
  memset(guarded,0xa5,sizeof(guarded));gb_lcd_render_band(frame,true,y,guarded+8);
  for(unsigned k=0;k<8;k++){assert(guarded[k]==0xa5);assert(guarded[sizeof(guarded)-1-k]==0xa5);}
  for(unsigned row=0;row<8;row++)for(unsigned x=0;x<266;x++){
   unsigned shade=expected_pixel(x,y+row),v=((rgb[shade][0]>>3)<<11)|((rgb[shade][1]>>2)<<5)|(rgb[shade][2]>>3);
   unsigned i=8+(row*266+x)*2;assert(guarded[i]==v>>8);assert(guarded[i+1]==(v&255));
  }
 }
 gb_lcd_render_band(frame,false,0,guarded+8);
 for(unsigned i=8;i<sizeof(guarded)-8;i+=2){assert(guarded[i]==0x9d&&guarded[i+1]==0xe1);}
 assert(GB_LCD_IMAGE_X==27&&GB_LCD_IMAGE_X*2+GB_LCD_IMAGE_WIDTH==320);
 trs_settings dst={.version=2,.sclk=41,.mosi=42,.cs=9,.dc=3,.rst=2,.madctl=40,.ssid="GB network",.password="gb-pass-123",.wifi_mode=1,.sta_ssid="My network",.sta_password="station-pass"};
 trs_settings saved={.version=2,.sclk=42,.mosi=41,.cs=2,.dc=9,.rst=3,.madctl=0x68,.ssid="TRS network",.password="trs-pass-123"};
 assert(settings_valid(&dst)&&settings_valid(&saved));
 trs_settings before=dst;settings_import_lcd(&dst,&saved);
 assert(dst.sclk==42&&dst.mosi==41&&dst.cs==2&&dst.dc==9&&dst.rst==3&&dst.madctl==0x68);
 settings_import_lcd(&before,&saved);assert(!memcmp(&before,&dst,sizeof(dst)));
 assert(!strcmp(dst.ssid,"GB network")&&!strcmp(dst.password,"gb-pass-123")&&dst.wifi_mode==1&&!strcmp(dst.sta_ssid,"My network")&&!strcmp(dst.sta_password,"station-pass"));
 puts("Game Boy TFT: all 63840 scaled pixels, RGB565 order, four shades, blank frame, borders and bounds: PASS");
 puts("Game Boy TFT: imports all six TRS-80 LCD settings while preserving Game Boy Wi-Fi settings: PASS");
}
