#include "lcd_backlight.h"
bool lcd_backlight_valid(const lcd_backlight_config *c,const int pins[5]){
 if(c->version!=1||c->brightness>100||c->enabled>1||c->inverted>1)return false;
 if(c->gpio!=21&&c->gpio!=47&&c->gpio!=48)return false;
 if(c->enabled)for(unsigned i=0;i<5;i++)if(pins[i]==c->gpio)return false;
 return true;
}
unsigned lcd_backlight_duty(const lcd_backlight_config *c){
 unsigned duty=(c->brightness*1023+50)/100;return c->inverted?1023-duty:duty;
}
