#include "lcd_backlight.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 int pins[]={41,42,9,3,2};
 lcd_backlight_config c={.version=1,.gpio=21,.brightness=100};
 assert(lcd_backlight_valid(&c,pins));
 for(unsigned invert=0;invert<2;invert++){
  c.inverted=invert;
  for(unsigned level=0;level<=100;level++){
   c.brightness=level;assert(lcd_backlight_valid(&c,pins));
   unsigned duty=lcd_backlight_duty(&c);assert(duty<=1023);
   c.inverted=!invert;assert(duty+lcd_backlight_duty(&c)==1023);c.inverted=invert;
   if(level==0)assert(duty==(invert?1023:0));
   if(level==100)assert(duty==(invert?0:1023));
  }
 }
 c.brightness=101;assert(!lcd_backlight_valid(&c,pins));c.brightness=50;
 c.version=2;assert(!lcd_backlight_valid(&c,pins));c.version=1;
 c.enabled=2;assert(!lcd_backlight_valid(&c,pins));c.enabled=1;
 c.inverted=2;assert(!lcd_backlight_valid(&c,pins));c.inverted=0;
 for(int gpio=0;gpio<49;gpio++){
  c.gpio=gpio;assert(lcd_backlight_valid(&c,pins)==(gpio==21||gpio==47||gpio==48));
 }
 c.gpio=21;
 for(unsigned i=0;i<5;i++){
  int before=pins[i];pins[i]=21;c.enabled=1;assert(!lcd_backlight_valid(&c,pins));
  c.enabled=0;assert(lcd_backlight_valid(&c,pins));pins[i]=before;
 }
 puts("Backlight: allowed GPIOs, every LCD pin conflict, both polarities and brightness 0-100: PASS");
}
