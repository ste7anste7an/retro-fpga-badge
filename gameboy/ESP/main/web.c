#include "machine.h"
#include "frame.h"
#include "display.h"
#include "settings.h"
#include "lcd_backlight.h"
#ifdef EMULATOR_LAUNCHER
#include "emulator_launcher.h"
#endif
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_spiffs.h"
#include "esp_system.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "lwip/tcp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef EMULATOR_LAUNCHER
extern const char page_start[] asm("_binary_gameboy_html_start");
#else
extern const char page_start[] asm("_binary_index_html_start");
#endif
#ifdef EMULATOR_LAUNCHER
extern const char page_end[] asm("_binary_gameboy_html_end");
#else
extern const char page_end[] asm("_binary_index_html_end");
#endif
static esp_err_t json(httpd_req_t *r,cJSON *j){
 if(!j)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Out of memory");
 char *s=cJSON_PrintUnformatted(j);cJSON_Delete(j);if(!s)return ESP_FAIL;
 httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_send(r,s,strlen(s));free(s);return e;
}
static cJSON *body(httpd_req_t *r){
 if(r->content_len<=0||r->content_len>1024){httpd_resp_set_hdr(r,"Connection","close");return NULL;}
 char data[1025];size_t n=0;
 while(n<r->content_len){int got=httpd_req_recv(r,data+n,r->content_len-n);if(got<=0)return NULL;n+=got;}
 data[n]=0;return cJSON_Parse(data);
}
static esp_err_t ok(httpd_req_t *r){return httpd_resp_send(r,"OK",2);}
static esp_err_t root(httpd_req_t *r){
#ifdef EMULATOR_LAUNCHER
 return launcher_send_emulator_page(r,page_start,page_end-page_start);
#else
 httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,page_start,page_end-page_start);
#endif
}
static esp_err_t status(httpd_req_t *r){
 uint8_t run=0,flags=0,gain=0,frame=0,buttons=0;
 if(machine_get(0xf000,&run)||machine_get(0xf001,&flags)||machine_get(0xf005,&gain)||machine_get(0xf006,&frame)||machine_get(0xf002,&buttons))return ESP_FAIL;
 cJSON *j=cJSON_CreateObject();char mode[24],ip[20];network_status(mode,sizeof(mode),ip,sizeof(ip));
 cJSON_AddNumberToObject(j,"lcd_frames_sent",gb_display_frames());
 cJSON_AddStringToObject(j,"model","Game Boy DMG");cJSON_AddStringToObject(j,"rom",game_name());
 cJSON_AddBoolToObject(j,"running",run);cJSON_AddBoolToObject(j,"ready",flags&2);cJSON_AddBoolToObject(j,"fault",flags&4);
 cJSON_AddNumberToObject(j,"buttons",buttons);cJSON_AddNumberToObject(j,"frame",frame);cJSON_AddNumberToObject(j,"volume",(gain*100+127)/255);
 cJSON_AddStringToObject(j,"wifi_mode",mode);cJSON_AddStringToObject(j,"wifi_ip",ip);return json(r,j);
}
static esp_err_t screen(httpd_req_t *r){
 static uint8_t data[GB_FRAME_BYTES+2];
 if(gb_frame_copy(data)!=ESP_OK)return ESP_FAIL;
 httpd_resp_set_type(r,"application/octet-stream");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_send(r,(char*)data,sizeof(data));
}
static esp_err_t keys(httpd_req_t *r){
 uint8_t key;if(r->content_len!=1){httpd_resp_set_hdr(r,"Connection","close");return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"One button byte required");}
 if(httpd_req_recv(r,(char*)&key,1)!=1)return ESP_FAIL;
 web_keys(key);return ok(r);
}
static esp_err_t audio(httpd_req_t *r){
 cJSON *j=body(r),*v=cJSON_GetObjectItem(j,"volume");
 if(!cJSON_IsNumber(v)||v->valuedouble!=(double)v->valueint||v->valueint<0||v->valueint>100){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Volume must be 0 to 100");}
 uint8_t gain=(v->valueint*255+50)/100,check=0;cJSON_Delete(j);
 if(machine_set(0xf005,gain)||machine_get(0xf005,&check)||check!=gain)return ESP_FAIL;
 return ok(r);
}
static esp_err_t files(httpd_req_t *r){
 DIR *d=opendir("/tapes");if(!d)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"ROM storage unavailable");
 cJSON *j=cJSON_CreateArray();struct dirent *entry;char path[80];struct stat st;
 while((entry=readdir(d)))if(rom_path(entry->d_name,path,sizeof(path))&&stat(path,&st)==0){
  cJSON *f=cJSON_CreateObject();cJSON_AddStringToObject(f,"name",entry->d_name);cJSON_AddNumberToObject(f,"size",st.st_size);cJSON_AddItemToArray(j,f);
 }closedir(d);return json(r,j);
}
static esp_err_t file(httpd_req_t *r){
 const char *name=r->uri+strlen("/api/roms/");char path[80];if(!rom_path(name,path,sizeof(path)))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Use a .gb filename with letters, digits, dot, dash or underscore");
 if(r->method==HTTP_DELETE){if(remove(path))return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"ROM not found");return ok(r);}
 if(r->method==HTTP_PUT){
  if(r->content_len!=16384&&r->content_len!=32768){httpd_resp_set_hdr(r,"Connection","close");return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"ROM-only cartridges must be 16 or 32 KiB");}
  char temporary[90];snprintf(temporary,sizeof(temporary),"%s.part",path);FILE *f=fopen(temporary,"wb");if(!f)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Cannot create ROM file");
  char b[1024];size_t remaining=r->content_len;bool good=true;
  while(remaining){int n=httpd_req_recv(r,b,remaining>sizeof(b)?sizeof(b):remaining);if(n<=0||fwrite(b,1,n,f)!=(size_t)n){good=false;break;}remaining-=n;}
  if(fclose(f))good=false;
  if(good)good=rom_validate_file(temporary);
  if(!good){remove(temporary);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Unsupported or corrupt ROM: use a ROM-only DMG cartridge with no cartridge RAM and a valid header checksum");}
  if(rename(temporary,path)){remove(temporary);return ESP_FAIL;}return ok(r);
 }
 FILE *f=fopen(path,"rb");if(!f)return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"ROM not found");
 httpd_resp_set_type(r,"application/octet-stream");char b[1024];size_t n;esp_err_t e=ESP_OK;
 while((n=fread(b,1,sizeof(b),f)))if((e=httpd_resp_send_chunk(r,b,n))!=ESP_OK)break;
 fclose(f);
 return e==ESP_OK?httpd_resp_send_chunk(r,NULL,0):e;
}
static esp_err_t action(httpd_req_t *r){
 cJSON *j=body(r),*a=cJSON_GetObjectItem(j,"action"),*name=cJSON_GetObjectItem(j,"name");esp_err_t e=ESP_ERR_INVALID_ARG;
 if(cJSON_IsString(a)){
  if(!strcmp(a->valuestring,"demo"))e=game_demo();
  else if(!strcmp(a->valuestring,"load")&&cJSON_IsString(name))e=game_load(name->valuestring);
  else if(!strcmp(a->valuestring,"reset"))e=game_reset();
  else if(!strcmp(a->valuestring,"stop"))e=machine_set(0xf000,0);
 }cJSON_Delete(j);if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Game action failed; check the ROM format");return ok(r);
}
static esp_err_t config(httpd_req_t *r){
 if(r->method==HTTP_GET){cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"ssid",settings.ssid);cJSON_AddStringToObject(j,"sta_ssid",settings.sta_ssid);cJSON_AddStringToObject(j,"wifi_mode",settings.wifi_mode?"sta":"ap");
  cJSON *lcd=cJSON_AddObjectToObject(j,"lcd");cJSON_AddNumberToObject(lcd,"sclk",settings.sclk);cJSON_AddNumberToObject(lcd,"mosi",settings.mosi);
  cJSON_AddNumberToObject(lcd,"cs",settings.cs);cJSON_AddNumberToObject(lcd,"dc",settings.dc);cJSON_AddNumberToObject(lcd,"rst",settings.rst);cJSON_AddNumberToObject(lcd,"madctl",settings.madctl);
  return json(r,j);}
 cJSON *j=body(r);if(!j)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid JSON");trs_settings next=settings;
 const char *names[]={"ssid","password","sta_ssid","sta_password"};char *targets[]={next.ssid,next.password,next.sta_ssid,next.sta_password};const unsigned limits[]={32,63,32,63};
 for(unsigned i=0;i<4;i++){cJSON *s=cJSON_GetObjectItem(j,names[i]);if(!s)continue;
  if(!cJSON_IsString(s)||strlen(s->valuestring)>limits[i]){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid Wi-Fi settings");}
  if((i==1||i==3)&&!s->valuestring[0])continue;
  memcpy(targets[i],s->valuestring,strlen(s->valuestring)+1);
 }
 cJSON *mode=cJSON_GetObjectItem(j,"wifi_mode");if(mode){if(!cJSON_IsString(mode)||(strcmp(mode->valuestring,"sta")&&strcmp(mode->valuestring,"ap"))){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid Wi-Fi mode");}next.wifi_mode=!strcmp(mode->valuestring,"sta");}
 cJSON_Delete(j);if(settings_save(&next)!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"SSID and 8–63 character passwords required");return httpd_resp_send(r,"Saved. Restart ESP32 to apply.",HTTPD_RESP_USE_STRLEN);
}
static void reboot_task(void *arg){(void)arg;vTaskDelay(pdMS_TO_TICKS(500));esp_restart();}
static esp_err_t reboot(httpd_req_t *r){esp_err_t e=ok(r);xTaskCreate(reboot_task,"reboot",2048,NULL,3,NULL);return e;}
static esp_err_t socket_open(httpd_handle_t h,int fd){(void)h;int on=1;return setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&on,sizeof(on))==0?ESP_OK:ESP_FAIL;}
static void route(httpd_handle_t h,const char *uri,httpd_method_t method,esp_err_t (*fn)(httpd_req_t*)){httpd_uri_t u={.uri=uri,.method=method,.handler=fn};ESP_ERROR_CHECK(httpd_register_uri_handler(h,&u));}
void web_start(void){
 network_start();httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();cfg.max_uri_handlers=24;cfg.stack_size=8192;cfg.uri_match_fn=httpd_uri_match_wildcard;cfg.open_fn=socket_open;
 httpd_handle_t h;// Combined builds add the launcher page and boot API alongside emulator routes.
#ifdef EMULATOR_LAUNCHER
 cfg.max_uri_handlers=32;
#endif
 ESP_ERROR_CHECK(httpd_start(&h,&cfg));
 lcd_backlight_register(h);
#ifdef EMULATOR_LAUNCHER
 launcher_register(h);
#endif
 route(h,"/",HTTP_GET,root);route(h,"/api/status",HTTP_GET,status);route(h,"/api/screen",HTTP_GET,screen);route(h,"/api/keys",HTTP_POST,keys);route(h,"/api/audio",HTTP_POST,audio);
 route(h,"/api/roms",HTTP_GET,files);route(h,"/api/roms/*",HTTP_GET,file);route(h,"/api/roms/*",HTTP_PUT,file);route(h,"/api/roms/*",HTTP_DELETE,file);
 route(h,"/api/action",HTTP_POST,action);route(h,"/api/config",HTTP_GET,config);route(h,"/api/config",HTTP_POST,config);route(h,"/api/reboot",HTTP_POST,reboot);
 ESP_LOGI("gameboy","Web server ready");
}
