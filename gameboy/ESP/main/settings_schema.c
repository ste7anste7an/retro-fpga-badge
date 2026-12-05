#include "settings.h"
#include <string.h>
bool settings_valid(const trs_settings *s){
 int pins[]={s->sclk,s->mosi,s->cs,s->dc,s->rst};
 for(unsigned i=0;i<5;i++){
  int p=pins[i];if(p!=2&&p!=3&&p!=9&&p!=21&&p!=41&&p!=42&&p!=47&&p!=48)return false;
  for(unsigned j=0;j<i;j++)if(pins[j]==p)return false;
 }
 return s->version==2&&s->wifi_mode<=1&&
  strnlen(s->sta_ssid,sizeof(s->sta_ssid))<=32&&strnlen(s->sta_password,sizeof(s->sta_password))<=63&&
  (s->wifi_mode==0 || (strnlen(s->sta_ssid,sizeof(s->sta_ssid))>0&&strnlen(s->sta_ssid,sizeof(s->sta_ssid))<=32&&
   strnlen(s->sta_password,sizeof(s->sta_password))>=8&&strnlen(s->sta_password,sizeof(s->sta_password))<=63))&&s->madctl>=0&&s->madctl<=255&&
  strnlen(s->ssid,sizeof(s->ssid))>0&&strnlen(s->ssid,sizeof(s->ssid))<=32&&
  strnlen(s->password,sizeof(s->password))>=8&&strnlen(s->password,sizeof(s->password))<=63;
}

bool settings_decode(const void *blob,size_t size,trs_settings *out){
 // v1's padded structure ends where the appended Wi-Fi mode starts.
 const size_t legacy_size=offsetof(trs_settings,wifi_mode);
 if(size!=legacy_size && size!=sizeof(*out))return false;
 trs_settings decoded={0};memcpy(&decoded,blob,size);
 if(size==legacy_size){if(decoded.version!=1)return false;decoded.version=2;}
 if(!settings_valid(&decoded))return false;
 *out=decoded;return true;
}

void settings_import_lcd(trs_settings *dst,const trs_settings *src){
 dst->sclk=src->sclk;dst->mosi=src->mosi;dst->cs=src->cs;
 dst->dc=src->dc;dst->rst=src->rst;dst->madctl=src->madctl;
}
