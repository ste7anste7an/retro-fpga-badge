#include "machine.h"
#include "settings.h"
#include "lcd_backlight.h"
#ifdef EMULATOR_LAUNCHER
#include "emulator_launcher.h"
#endif
#include "debugger.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifdef EMULATOR_LAUNCHER
extern const char html_start[] asm("_binary_trs80_html_start");
#else
extern const char html_start[] asm("_binary_index_html_start");
#endif
#ifdef EMULATOR_LAUNCHER
extern const char html_end[] asm("_binary_trs80_html_end");
#else
extern const char html_end[] asm("_binary_index_html_end");
#endif
static esp_err_t json_response(httpd_req_t *r,cJSON *j){
 if(!j)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"out of memory");
 char *text=cJSON_PrintUnformatted(j);cJSON_Delete(j);
 if(!text)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"out of memory");
 httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_send(r,text,HTTPD_RESP_USE_STRLEN);free(text);return e;
}
static esp_err_t ok(httpd_req_t *r){return httpd_resp_send(r,"OK",HTTPD_RESP_USE_STRLEN);}
static cJSON *read_json(httpd_req_t *r){
 if(r->content_len<=0||r->content_len>1024)return NULL;
 char b[1025];size_t n=0;
 while(n<r->content_len){int got=httpd_req_recv(r,b+n,r->content_len-n);if(got<=0)return NULL;n+=got;}
 b[n]=0;return cJSON_Parse(b);
}
static esp_err_t root(httpd_req_t *r){
#ifdef EMULATOR_LAUNCHER
 return launcher_send_emulator_page(r,html_start,html_end-html_start);
#else
 httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,html_start,html_end-html_start);
#endif
}
static unsigned audio_percent(uint8_t gain){
 unsigned percent=((unsigned)gain*100+127)/255;
 return gain&&percent==0?1:percent; // Only an actual zero gain is "muted".
}
static esp_err_t status(httpd_req_t *r){
 uint8_t run=0,ff=0,tape=0,gain=0;ESP_ERROR_CHECK(machine_get(REG_RUN,&run));
 ESP_ERROR_CHECK(machine_get(REG_AUDIO_VOLUME,&gain));
 ESP_ERROR_CHECK(machine_get(REG_PORT_FF,&ff));ESP_ERROR_CHECK(machine_get(REG_TAPE_STATUS,&tape));
 cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"model","Model I / Level II 1.3");
 char netmode[24],netip[20];network_status(netmode,sizeof(netmode),netip,sizeof(netip));
 cJSON_AddStringToObject(j,"wifi_mode",netmode);cJSON_AddStringToObject(j,"wifi_ip",netip);
 cJSON_AddNumberToObject(j,"ram_kib",32);cJSON_AddBoolToObject(j,"running",run!=0);
 cJSON_AddNumberToObject(j,"audio_volume",audio_percent(gain));
 cJSON_AddNumberToObject(j,"audio_gain",gain);
 cJSON_AddBoolToObject(j,"wide",(ff&8)!=0);cJSON_AddNumberToObject(j,"tape_status",tape);
 size_t total=0,used=0;esp_spiffs_info("tapes",&total,&used);
 char message[96];tape_message(message,sizeof(message));cJSON_AddStringToObject(j,"tape",message);
 cJSON_AddNumberToObject(j,"flash_total",total);cJSON_AddNumberToObject(j,"flash_used",used);
 return json_response(r,j);
}
static esp_err_t audio(httpd_req_t *r){
 cJSON *j=read_json(r);if(!j)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid JSON");
 cJSON *v=cJSON_GetObjectItem(j,"volume");
 if(!cJSON_IsNumber(v)||v->valuedouble!=(double)v->valueint||v->valueint<0||v->valueint>100){
  cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Volume must be an integer from 0 to 100");
 }
 uint8_t gain=(v->valueint*255+50)/100;cJSON_Delete(j);
 esp_err_t e=machine_set(REG_AUDIO_VOLUME,gain);uint8_t actual=0;
 if(e==ESP_OK)e=machine_get(REG_AUDIO_VOLUME,&actual);
 if(e!=ESP_OK||actual!=gain)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"FPGA volume write/readback failed");
 j=cJSON_CreateObject();cJSON_AddNumberToObject(j,"volume",audio_percent(actual));
 cJSON_AddNumberToObject(j,"gain",actual);return json_response(r,j);
}
static esp_err_t screen(httpd_req_t *r){
 uint8_t b[1025];ESP_ERROR_CHECK(machine_read(0x3c00,b,1024));ESP_ERROR_CHECK(machine_get(REG_PORT_FF,b+1024));
 httpd_resp_set_type(r,"application/octet-stream");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_send(r,(const char*)b,sizeof(b));
}
static esp_err_t files(httpd_req_t *r){
 DIR *d=opendir("/tapes");if(!d)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Tape filesystem not mounted");
 cJSON *j=cJSON_CreateArray();struct dirent *entry;
 while((entry=readdir(d))){
  char path[80];if(!storage_path(entry->d_name,path,sizeof(path)))continue;
  if(strstr(entry->d_name,".part")||!strcmp(entry->d_name,"model1-level2.rom"))continue;
  struct stat st;if(stat(path,&st)!=0)continue;
  cJSON *f=cJSON_CreateObject();cJSON_AddStringToObject(f,"name",entry->d_name);cJSON_AddNumberToObject(f,"size",st.st_size);cJSON_AddItemToArray(j,f);
 }
 closedir(d);return json_response(r,j);
}
static esp_err_t file_access(httpd_req_t *r){
 char path[80];const char *name=r->uri+strlen("/api/files/");
 if(!storage_path(name,path,sizeof(path)))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid filename");
 if(r->method==HTTP_DELETE){
  if(remove(path)!=0)return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"File not found");
  return ok(r);
 }
 if(r->method==HTTP_PUT){
  if(!strcmp(name,"model1-level2.rom")&&r->content_len!=12288)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"System ROM must be exactly 12288 bytes");
  if(r->content_len<=0||r->content_len>1024*1024)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"File must be 1 byte to 1 MiB");
  char temp[88];snprintf(temp,sizeof(temp),"%s.part",path);FILE *f=fopen(temp,"wb");
  if(!f)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Cannot create file");
  char b[1024];size_t remaining=r->content_len;bool good=true;
  while(remaining){int got=httpd_req_recv(r,b,remaining>sizeof(b)?sizeof(b):remaining);
   if(got<=0||fwrite(b,1,got,f)!=(size_t)got){good=false;break;}remaining-=got;
  }
  if(fclose(f)!=0)good=false;
  if(good&&rename(temp,path)==0)return ok(r);
  remove(temp);return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Upload failed; previous file retained");
 }
 FILE *f=fopen(path,"rb");if(!f)return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"File not found");
 httpd_resp_set_type(r,"application/octet-stream");
 char attachment[100];snprintf(attachment,sizeof(attachment),"attachment; filename=\"%s\"",name);httpd_resp_set_hdr(r,"Content-Disposition",attachment);
 char b[1024];size_t n;esp_err_t e=ESP_OK;
 while((n=fread(b,1,sizeof(b),f)))if((e=httpd_resp_send_chunk(r,b,n))!=ESP_OK)break;
 fclose(f);if(e==ESP_OK)e=httpd_resp_send_chunk(r,NULL,0);return e;
}
static esp_err_t action(httpd_req_t *r){
 cJSON *j=read_json(r);if(!j)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid JSON");
 cJSON *a=cJSON_GetObjectItem(j,"action"),*name=cJSON_GetObjectItem(j,"name");
 esp_err_t e=ESP_ERR_INVALID_ARG;
 if(cJSON_IsString(a)){
  const char *n=cJSON_IsString(name)?name->valuestring:NULL;
  if(!strcmp(a->valuestring,"fastload")){
   char message[96];e=debugger_fast_load(n,message,sizeof(message));cJSON_Delete(j);
   if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Instant load failed: use a valid SYSTEM CAS/CMD within 32 KiB RAM; BASIC tapes require CLOAD");
   return httpd_resp_send(r,message,HTTPD_RESP_USE_STRLEN);
  }
  if(!strcmp(a->valuestring,"play"))e=tape_play(n);
  else if(!strcmp(a->valuestring,"record"))e=tape_record(n);
  else if(!strcmp(a->valuestring,"stop")){tape_stop();e=ESP_OK;}
  else if(!strcmp(a->valuestring,"reset")){e=debugger_control("reset",0,false);}
 }
 cJSON_Delete(j);if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Action failed: check filename and cassette format");return ok(r);
}
static esp_err_t live_keys(httpd_req_t *r){
 if(r->content_len!=8)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Eight keyboard matrix bytes required");
 uint8_t rows[8];size_t n=0;
 while(n<sizeof(rows)){
  int got=httpd_req_recv(r,(char*)rows+n,sizeof(rows)-n);if(got<=0)return ESP_FAIL;n+=got;
 }
 keyboard_web_set(rows);return ok(r);
}
static esp_err_t key(httpd_req_t *r){
 if(r->content_len<=0||r->content_len>256)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"1 to 256 ASCII bytes required");
 char b[256];size_t n=0;
 while(n<r->content_len){int got=httpd_req_recv(r,b+n,r->content_len-n);if(got<=0)return ESP_FAIL;n+=got;}
 for(size_t i=0;i<n;i++)if(!keyboard_send((uint8_t)b[i]))return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Keyboard queue full; some text already queued");
 return ok(r);
}
static esp_err_t configure(httpd_req_t *r){
 if(r->method==HTTP_GET){
  cJSON *j=cJSON_CreateObject();
  cJSON_AddNumberToObject(j,"sclk",settings.sclk);cJSON_AddNumberToObject(j,"mosi",settings.mosi);
  cJSON_AddNumberToObject(j,"cs",settings.cs);cJSON_AddNumberToObject(j,"dc",settings.dc);
  cJSON_AddNumberToObject(j,"rst",settings.rst);cJSON_AddNumberToObject(j,"madctl",settings.madctl);
  cJSON_AddStringToObject(j,"ssid",settings.ssid);
  cJSON_AddStringToObject(j,"wifi_mode",settings.wifi_mode?"sta":"ap");
  cJSON_AddStringToObject(j,"sta_ssid",settings.sta_ssid);
  cJSON_AddBoolToObject(j,"sta_password_set",settings.sta_password[0]!=0);
  return json_response(r,j);
 }
 cJSON *j=read_json(r);if(!j)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid JSON");
 trs_settings next=settings;
 const char *names[]={"sclk","mosi","cs","dc","rst","madctl"};
 int32_t *values[]={&next.sclk,&next.mosi,&next.cs,&next.dc,&next.rst,&next.madctl};
 for(unsigned i=0;i<6;i++){
  cJSON *v=cJSON_GetObjectItem(j,names[i]);if(v){if(!cJSON_IsNumber(v)||v->valuedouble!=(double)v->valueint){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Integer settings required");}*values[i]=v->valueint;}
 }
 cJSON *ssid=cJSON_GetObjectItem(j,"ssid"),*pass=cJSON_GetObjectItem(j,"password");
 if(ssid&&(!cJSON_IsString(ssid)||strlen(ssid->valuestring)>32)){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid SSID");}
 if(pass&&(!cJSON_IsString(pass)||strlen(pass->valuestring)>63)){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid password");}
 if(ssid)snprintf(next.ssid,sizeof(next.ssid),"%s",ssid->valuestring);
 if(pass&&pass->valuestring[0])snprintf(next.password,sizeof(next.password),"%s",pass->valuestring);
 cJSON *mode=cJSON_GetObjectItem(j,"wifi_mode"),*station=cJSON_GetObjectItem(j,"sta_ssid"),*secret=cJSON_GetObjectItem(j,"sta_password");
 if(mode){
  if(!cJSON_IsString(mode)||(strcmp(mode->valuestring,"ap")&&strcmp(mode->valuestring,"sta"))){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid Wi-Fi mode");}
  next.wifi_mode=!strcmp(mode->valuestring,"sta");
 }
 if(station){
  if(!cJSON_IsString(station)||strlen(station->valuestring)>32){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid station SSID");}
  snprintf(next.sta_ssid,sizeof(next.sta_ssid),"%s",station->valuestring);
 }
 if(secret){
  if(!cJSON_IsString(secret)||strlen(secret->valuestring)>63){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid station password");}
  if(secret->valuestring[0])snprintf(next.sta_password,sizeof(next.sta_password),"%s",secret->valuestring);
 }
 const int lcd_pins[]={next.sclk,next.mosi,next.cs,next.dc,next.rst};
 if(lcd_backlight_lcd_conflict(lcd_pins)){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"An LCD pin is reserved for backlight PWM; disable/reassign the backlight first");}
 cJSON_Delete(j);if(settings_save(&next)!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid/conflicting pins or Wi-Fi settings (station requires SSID and an 8-63 character password)");
 return httpd_resp_send(r,"Saved. Restart to apply.",HTTPD_RESP_USE_STRLEN);
}
static bool json_address(cJSON *j,const char *name,uint16_t *value){
 cJSON *v=cJSON_GetObjectItem(j,name);
 if(!v)return false;
 if(!cJSON_IsNumber(v)||v->valuedouble!=(double)v->valueint||v->valueint<0||v->valueint>65535)return false;
 *value=(uint16_t)v->valueint;return true;
}
static esp_err_t debug_api(httpd_req_t *r){
 if(r->method==HTTP_GET){
  char query[96],value[16];uint16_t address=0x4000,disasm=0;bool follow=true;
  if(httpd_req_get_url_query_len(r)>0){
   if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Query too long");
   const char *names[]={"addr","disasm"};
   for(unsigned i=0;i<2;i++)if(httpd_query_key_value(query,names[i],value,sizeof(value))==ESP_OK){
    char *end;unsigned long n=strtoul(value,&end,16);
    if(!value[0]||*end||n>65535)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid hex address");
    if(i==0)address=n;else{disasm=n;follow=false;}
   }
  }
  return json_response(r,debugger_state(address,disasm,follow));
 }
 cJSON *j=read_json(r);if(!j)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid JSON");
 cJSON *a=cJSON_GetObjectItem(j,"action");esp_err_t e=ESP_ERR_INVALID_ARG;
 if(cJSON_IsString(a)){
  uint16_t address=0;
  if(!strcmp(a->valuestring,"breakpoint")){
   cJSON *enabled=cJSON_GetObjectItem(j,"enabled");
   if(json_address(j,"address",&address)&&cJSON_IsBool(enabled))e=debugger_control("breakpoint",address,cJSON_IsTrue(enabled));
  }else if(!strcmp(a->valuestring,"poke")){
   cJSON *text=cJSON_GetObjectItem(j,"bytes");
   if(json_address(j,"address",&address)&&cJSON_IsString(text)){
    uint8_t bytes[256];size_t used=0;int high=-1;bool valid=true;
    for(const char *p=text->valuestring;*p;p++){
     unsigned char c=(unsigned char)*p;if(isspace(c))continue;
     if(!isxdigit(c)||used==sizeof(bytes)){valid=false;break;}
     int digit=isdigit(c)?c-'0':tolower(c)-'a'+10;
     if(high<0)high=digit;else{bytes[used++]=(uint8_t)((high<<4)|digit);high=-1;}
    }
    if(valid&&high<0&&used)e=debugger_poke(address,bytes,used);
   }
  }else e=debugger_control(a->valuestring,0,false);
 }
 cJSON_Delete(j);if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Debugger command failed or invalid memory range");
 return ok(r);
}
static void reboot_task(void *arg){(void)arg;vTaskDelay(pdMS_TO_TICKS(500));esp_restart();}
static esp_err_t reboot(httpd_req_t *r){tape_stop();esp_err_t e=ok(r);xTaskCreate(reboot_task,"reboot",2048,NULL,3,NULL);return e;}
static void route(httpd_handle_t h,const char *uri,httpd_method_t method,esp_err_t (*fn)(httpd_req_t*)){
 httpd_uri_t u={.uri=uri,.method=method,.handler=fn};ESP_ERROR_CHECK(httpd_register_uri_handler(h,&u));
}
void web_start(void){
 network_start();
 httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();cfg.max_uri_handlers=24;cfg.stack_size=8192;cfg.uri_match_fn=httpd_uri_match_wildcard;
 httpd_handle_t h=NULL;// Combined builds add the launcher page and boot API alongside emulator routes.
#ifdef EMULATOR_LAUNCHER
 cfg.max_uri_handlers=32;
#endif
 ESP_ERROR_CHECK(httpd_start(&h,&cfg));
 lcd_backlight_register(h);
#ifdef EMULATOR_LAUNCHER
 launcher_register(h);
#endif
 route(h,"/",HTTP_GET,root);route(h,"/api/status",HTTP_GET,status);route(h,"/api/screen",HTTP_GET,screen);
 route(h,"/api/files",HTTP_GET,files);
 route(h,"/api/files/*",HTTP_GET,file_access);route(h,"/api/files/*",HTTP_PUT,file_access);route(h,"/api/files/*",HTTP_DELETE,file_access);
 route(h,"/api/debug",HTTP_GET,debug_api);route(h,"/api/debug",HTTP_POST,debug_api);
 route(h,"/api/action",HTTP_POST,action);route(h,"/api/key",HTTP_POST,key);
 route(h,"/api/keys",HTTP_POST,live_keys);
 route(h,"/api/audio",HTTP_POST,audio);
 route(h,"/api/config",HTTP_GET,configure);route(h,"/api/config",HTTP_POST,configure);route(h,"/api/reboot",HTTP_POST,reboot);
 ESP_LOGI("trs80","Web server ready");
}
