#include "emulator_launcher.h"
#include "gamepad.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static emulator_kind active,selected;
static bool restarting;
static uint32_t boot_id;
static void (*prepare_restart)(void);
extern const char page_start[] asm("_binary_launcher_html_start");
extern const char page_end[] asm("_binary_launcher_html_end");
const char *launcher_name(emulator_kind k){return k==EMULATOR_TRS80?"trs80":"gameboy";}
emulator_kind launcher_init(void){
 // Never erase either emulator's settings on an NVS initialization failure.
 ESP_ERROR_CHECK(nvs_flash_init());
 nvs_handle_t n;uint8_t boot=EMULATOR_GAMEBOY;
 esp_err_t e=nvs_open("emulator",NVS_READONLY,&n);
 if(e==ESP_OK){
  e=nvs_get_u8(n,"boot",&boot);nvs_close(n);
  if(e!=ESP_OK&&e!=ESP_ERR_NVS_NOT_FOUND)ESP_ERROR_CHECK(e);
 }else if(e!=ESP_ERR_NVS_NOT_FOUND)ESP_ERROR_CHECK(e);
 if(boot>EMULATOR_TRS80)boot=EMULATOR_GAMEBOY;
 active=selected=(emulator_kind)boot;boot_id=esp_random();return active;
}
void launcher_set_shutdown(void (*fn)(void)){prepare_restart=fn;}
static esp_err_t send_json(httpd_req_t *r,cJSON *j){
 if(!j)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Out of memory");
 char *text=cJSON_PrintUnformatted(j);cJSON_Delete(j);
 if(!text)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Out of memory");
 httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_send(r,text,HTTPD_RESP_USE_STRLEN);free(text);return e;
}
static esp_err_t boot_status(httpd_req_t *r){
 cJSON *j=cJSON_CreateObject();if(!j)return send_json(r,NULL);
 cJSON_AddStringToObject(j,"active",launcher_name(active));
 cJSON_AddStringToObject(j,"boot",launcher_name(selected));
 cJSON_AddBoolToObject(j,"restarting",restarting);
 cJSON_AddNumberToObject(j,"boot_id",boot_id);
 cJSON *choices=cJSON_AddArrayToObject(j,"choices");
 cJSON_AddItemToArray(choices,cJSON_CreateString("gameboy"));
 cJSON_AddItemToArray(choices,cJSON_CreateString("trs80"));
 return send_json(r,j);
}
static void restart_task(void *arg){
 (void)arg;vTaskDelay(pdMS_TO_TICKS(750));
 // Finish a cassette recording, release keys and mute before resetting.
 if(prepare_restart)prepare_restart();
 esp_restart();
}
static esp_err_t boot_save(httpd_req_t *r){
 if(restarting){httpd_resp_set_status(r,"409 Conflict");return httpd_resp_sendstr(r,"Restart already scheduled");}
 if(r->content_len<=0||r->content_len>256){
  httpd_resp_set_hdr(r,"Connection","close");
  return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Expected a small JSON object");
 }
 char body[257];size_t used=0;
 while(used<r->content_len){
  int n=httpd_req_recv(r,body+used,r->content_len-used);
  if(n<=0)return ESP_FAIL;
  used+=n;
 }
 body[used]=0;
 cJSON *j=cJSON_ParseWithLengthOpts(body,used+1,NULL,true);
 cJSON *boot=cJSON_GetObjectItemCaseSensitive(j,"boot");
 cJSON *restart=cJSON_GetObjectItemCaseSensitive(j,"restart");
 if(!cJSON_IsObject(j)||!cJSON_IsString(boot)||
    (strcmp(boot->valuestring,"gameboy")&&strcmp(boot->valuestring,"trs80"))||
    (restart&&!cJSON_IsBool(restart))){
  cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"boot must be gameboy or trs80; restart must be boolean");
 }
 emulator_kind next=!strcmp(boot->valuestring,"trs80")?EMULATOR_TRS80:EMULATOR_GAMEBOY;
 bool reboot=cJSON_IsTrue(restart);cJSON_Delete(j);
 nvs_handle_t n;esp_err_t e=nvs_open("emulator",NVS_READWRITE,&n);
 if(e==ESP_OK){e=nvs_set_u8(n,"boot",next);if(e==ESP_OK)e=nvs_commit(n);nvs_close(n);}
 if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Boot choice could not be saved");
 selected=next;
 if(reboot){
  restarting=true;
  if(xTaskCreate(restart_task,"emu_restart",4096,NULL,3,NULL)!=pdPASS){
   restarting=false;return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Choice saved, but restart task could not start");
  }
 }
 return boot_status(r);
}
static esp_err_t launcher_page(httpd_req_t *r){
 httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_send(r,page_start,page_end-page_start);
}
void launcher_register(httpd_handle_t h){
 gamepad_register(h);
 const httpd_uri_t routes[]={
  {.uri="/launcher",.method=HTTP_GET,.handler=launcher_page},
  {.uri="/api/boot",.method=HTTP_GET,.handler=boot_status},
  {.uri="/api/boot",.method=HTTP_POST,.handler=boot_save}};
 for(unsigned i=0;i<sizeof(routes)/sizeof(routes[0]);i++)ESP_ERROR_CHECK(httpd_register_uri_handler(h,&routes[i]));
}
esp_err_t launcher_send_emulator_page(httpd_req_t *r,const char *page,size_t size){
 // Insert navigation inside the existing document; its scripts and APIs retain
 // their original paths. Standalone builds continue to serve the original page.
 const char *body=strstr(page,"<body");
 const char *insert=body?memchr(body,'>',size-(size_t)(body-page)):NULL;
 // The existing pages may omit the optional HTML body start tag.
 const char *position=insert?insert+1:strstr(page,"<header");
 if(!position)return httpd_resp_send(r,page,size);
 size_t prefix=(size_t)(position-page);
 httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_send_chunk(r,page,prefix);
 char nav[600];snprintf(nav,sizeof(nav),
  "<nav aria-label=\"Emulator selection\" style=\"padding:12px 20px;background:#162326;color:#e0eae5;font:16px sans-serif\">"
  "<a href=\"/launcher\" style=\"color:#b6ed92\">Switch emulator / boot settings</a>"
  "<a href=\"/gamepad\" style=\"margin-left:18px;color:#b6ed92\">Gamepad settings</a>"
  "<span style=\"margin-left:18px\">Running: %s</span></nav>",active==EMULATOR_TRS80?"TRS-80":"Game Boy");
 if(e==ESP_OK)e=httpd_resp_sendstr_chunk(r,nav);
 if(e==ESP_OK)e=httpd_resp_send_chunk(r,page+prefix,size-prefix);
 if(e==ESP_OK)e=httpd_resp_send_chunk(r,NULL,0);
 return e;
}
// Wi-Fi is shared; LCD pin settings and the last Game Boy ROM remain in their
// original namespaces. Do not copy passwords into boot API responses.
typedef struct {
 uint32_t version,mode;
 char ssid[33],password[64],station[33],secret[64];
} network_settings;
static bool valid_network(const network_settings *v){
 size_t s=strnlen(v->ssid,33),p=strnlen(v->password,64);
 size_t st=strnlen(v->station,33),secret=strnlen(v->secret,64);
 return v->version==1&&v->mode<=1&&s>0&&s<=32&&p>=8&&p<=63&&st<=32&&secret<=63&&
  (!v->mode||(st>0&&secret>=8));
}
static esp_err_t store_network(const network_settings *v){
 if(!valid_network(v))return ESP_ERR_INVALID_ARG;
 nvs_handle_t n;esp_err_t e=nvs_open("emulator",NVS_READWRITE,&n);
 if(e==ESP_OK){e=nvs_set_blob(n,"network",v,sizeof(*v));if(e==ESP_OK)e=nvs_commit(n);nvs_close(n);}
 return e;
}
esp_err_t launcher_network_save(uint32_t mode,const char *ssid,const char *password,const char *station,const char *secret){
 network_settings v={.version=1,.mode=mode};
 if(strlen(ssid)>32||strlen(password)>63||strlen(station)>32||strlen(secret)>63)return ESP_ERR_INVALID_ARG;
 strcpy(v.ssid,ssid);strcpy(v.password,password);strcpy(v.station,station);strcpy(v.secret,secret);
 return store_network(&v);
}
esp_err_t launcher_network_apply(uint32_t *mode,char ssid[33],char password[64],char station[33],char secret[64]){
 network_settings v={0};size_t len=sizeof(v);nvs_handle_t n;
 esp_err_t e=nvs_open("emulator",NVS_READONLY,&n);
 if(e==ESP_OK){e=nvs_get_blob(n,"network",&v,&len);nvs_close(n);}
 if(e==ESP_ERR_NVS_NOT_FOUND)return launcher_network_save(*mode,ssid,password,station,secret);
 if(e!=ESP_OK)return e;
 if(len!=sizeof(v)||!valid_network(&v))return ESP_ERR_INVALID_STATE;
 *mode=v.mode;memcpy(ssid,v.ssid,33);memcpy(password,v.password,64);
 memcpy(station,v.station,33);memcpy(secret,v.secret,64);return ESP_OK;
}
