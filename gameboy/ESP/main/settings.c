#include "settings.h"
#ifdef EMULATOR_LAUNCHER
#include "emulator_launcher.h"
#endif
#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_mac.h"
#include "nvs.h"
#include "nvs_flash.h"
trs_settings settings;
void settings_init(void){
 esp_err_t e=nvs_flash_init();
 // Do not erase existing TRS-80 NVS on initialization failure.
 ESP_ERROR_CHECK(e);uint8_t mac[6];ESP_ERROR_CHECK(esp_read_mac(mac,ESP_MAC_WIFI_SOFTAP));
 settings=(trs_settings){.version=2,.sclk=41,.mosi=42,.cs=9,.dc=3,.rst=2,.madctl=40};
#ifdef CONFIG_TRS_LCD_SCLK
 settings.sclk=CONFIG_TRS_LCD_SCLK;settings.mosi=CONFIG_TRS_LCD_MOSI;
 settings.cs=CONFIG_TRS_LCD_CS;settings.dc=CONFIG_TRS_LCD_DC;
 settings.rst=CONFIG_TRS_LCD_RST;settings.madctl=CONFIG_TRS_LCD_MADCTL;
#endif
 snprintf(settings.ssid,sizeof(settings.ssid),"GameBoy-%02X%02X",mac[4],mac[5]);
 snprintf(settings.password,sizeof(settings.password),"gameboy-2026");
 nvs_handle_t n;trs_settings saved={0};size_t len=sizeof(saved);
 bool restored=false;
 if(nvs_open("gameboy",NVS_READONLY,&n)==ESP_OK){
  if(nvs_get_blob(n,"settings",&saved,&len)==ESP_OK&&settings_decode(&saved,len,&saved)){settings=saved;restored=true;}
  nvs_close(n);
 }
 if(nvs_open("trs80",NVS_READONLY,&n)==ESP_OK){
  len=sizeof(saved);if(nvs_get_blob(n,"settings",&saved,&len)==ESP_OK&&settings_decode(&saved,len,&saved)){
   // LCD wiring always comes from TRS-80, even with saved Game Boy Wi-Fi settings.
   settings_import_lcd(&settings,&saved);
   if(!restored){settings.wifi_mode=saved.wifi_mode;memcpy(settings.sta_ssid,saved.sta_ssid,sizeof(settings.sta_ssid));memcpy(settings.sta_password,saved.sta_password,sizeof(settings.sta_password));}
  }nvs_close(n);
 }
#ifdef EMULATOR_LAUNCHER
 ESP_ERROR_CHECK(launcher_network_apply(&settings.wifi_mode,settings.ssid,settings.password,settings.sta_ssid,settings.sta_password));
#endif
}
esp_err_t settings_save(const trs_settings *s){
 if(!settings_valid(s))return ESP_ERR_INVALID_ARG;
 nvs_handle_t n;esp_err_t e=nvs_open("gameboy",NVS_READWRITE,&n);if(e!=ESP_OK)return e;
 e=nvs_set_blob(n,"settings",s,sizeof(*s));if(e==ESP_OK)e=nvs_commit(n);nvs_close(n);
#ifdef EMULATOR_LAUNCHER
 if(e==ESP_OK)e=launcher_network_save(s->wifi_mode,s->ssid,s->password,s->sta_ssid,s->sta_password);
#endif
 return e;
}
