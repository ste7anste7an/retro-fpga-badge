#include "lcd_render.h"
void gb_lcd_render_band(const uint8_t frame[5760],bool ready,unsigned y,uint8_t out[GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2]){
 // Same RGB colours as the browser, quantized to RGB565.
 static const uint16_t palette[]={0x9de1,0x8d61,0x3306,0x09c1};
 for(unsigned row=0;row<GB_LCD_BAND_ROWS;row++){
  unsigned sy=(y+row)*144/GB_LCD_HEIGHT;
  for(unsigned x=0;x<GB_LCD_IMAGE_WIDTH;x++){
   unsigned sx=x*160/GB_LCD_IMAGE_WIDTH,index=sy*160+sx;
   unsigned shade=ready?(frame[index/4]>>((index%4)*2))&3:0;
   uint16_t rgb=palette[shade];*out++=rgb>>8;*out++=rgb;
  }
 }
}
