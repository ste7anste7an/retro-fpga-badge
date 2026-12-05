#include "settings.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 trs_settings s={.version=2,.sclk=41,.mosi=42,.cs=9,.dc=3,.rst=2,.madctl=40};
 strcpy(s.ssid,"TRS80-OLD");strcpy(s.password,"oldpassword");
 assert(settings_valid(&s));
 trs_settings legacy=s;legacy.version=1;trs_settings decoded;
 assert(settings_decode(&legacy,offsetof(trs_settings,wifi_mode),&decoded));
 assert(decoded.version==2&&decoded.wifi_mode==0&&!strcmp(decoded.ssid,"TRS80-OLD"));
 assert(decoded.sta_ssid[0]==0&&decoded.sta_password[0]==0);
 s.wifi_mode=1;assert(!settings_valid(&s));
 strcpy(s.sta_ssid,"Home WiFi");strcpy(s.sta_password,"homepassword");assert(settings_valid(&s));
 assert(settings_decode(&s,sizeof(s),&decoded)&&!strcmp(decoded.sta_ssid,"Home WiFi"));
 memset(s.sta_password,'X',sizeof(s.sta_password));assert(!settings_valid(&s));
 s=decoded;s.cs=s.dc;assert(!settings_valid(&s));
 assert(!settings_decode(&legacy,7,&decoded));
 puts("Settings: v1 AP migration, v2 station persistence, credentials and GPIO validation: PASS");
}
