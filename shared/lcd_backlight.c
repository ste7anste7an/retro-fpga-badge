#include "lcd_backlight.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "nvs.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static SemaphoreHandle_t lock;
static int display_pins[5],routed=-1;
static bool timer_ready,conflict;
static lcd_backlight_config config={.version=1,.gpio=21,.brightness=100};
extern const char page_start[] asm("_binary_backlight_html_start");
extern const char page_end[] asm("_binary_backlight_html_end");
static esp_err_t apply(const lcd_backlight_config *c){
 if(routed>=0){
  esp_err_t e=ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,config.inverted);if(e!=ESP_OK)return e;
  e=gpio_reset_pin(routed);if(e!=ESP_OK)return e;
  e=gpio_set_pull_mode(routed,GPIO_FLOATING);if(e!=ESP_OK)return e;
  e=gpio_set_direction(routed,GPIO_MODE_INPUT);if(e!=ESP_OK)return e;
  routed=-1;
 }
 if(!c->enabled)return ESP_OK;
 if(!timer_ready){
  ledc_timer_config_t timer={.speed_mode=LEDC_LOW_SPEED_MODE,.timer_num=LEDC_TIMER_0,
   .duty_resolution=LEDC_TIMER_10_BIT,.freq_hz=5000,.clk_cfg=LEDC_AUTO_CLK};
  esp_err_t e=ledc_timer_config(&timer);if(e!=ESP_OK)return e;timer_ready=true;
 }
 ledc_channel_config_t channel={.gpio_num=c->gpio,.speed_mode=LEDC_LOW_SPEED_MODE,
  .channel=LEDC_CHANNEL_0,.intr_type=LEDC_INTR_DISABLE,.timer_sel=LEDC_TIMER_0,.duty=c->inverted?1023:0};
 esp_err_t e=ledc_channel_config(&channel);if(e!=ESP_OK)return e;routed=c->gpio;
 // Exact DC levels at the endpoints; update_duty resumes PWM after stop.
 if(c->brightness==0||c->brightness==100)return ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,(c->brightness==100)^c->inverted);
 e=ledc_set_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,lcd_backlight_duty(c));
 return e==ESP_OK?ledc_update_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0):e;
}
void lcd_backlight_init(const int pins[5]){
 lock=xSemaphoreCreateMutex();configASSERT(lock);memcpy(display_pins,pins,sizeof(display_pins));
 nvs_handle_t n;size_t len=sizeof(config);lcd_backlight_config saved;
 if(nvs_open("backlight",NVS_READONLY,&n)==ESP_OK){
  if(nvs_get_blob(n,"settings",&saved,&len)==ESP_OK&&len==sizeof(saved)){
   int none[5]={-1,-1,-1,-1,-1};if(lcd_backlight_valid(&saved,none))config=saved;
  }nvs_close(n);
 }
 conflict=!lcd_backlight_valid(&config,display_pins);
 if(conflict){ESP_LOGW("backlight","GPIO conflicts with LCD wiring; PWM disabled");return;}
 esp_err_t e=apply(&config);
 if(e!=ESP_OK)ESP_LOGE("backlight","PWM unavailable: %s",esp_err_to_name(e));
}
bool lcd_backlight_lcd_conflict(const int pins[5]){
 if(!lock)return false;
 xSemaphoreTake(lock,portMAX_DELAY);bool found=false;
 if(config.enabled)for(unsigned i=0;i<5;i++)if(pins[i]==config.gpio)found=true;
 xSemaphoreGive(lock);return found;
}
static esp_err_t send_json(httpd_req_t *r){
 cJSON *j=cJSON_CreateObject();if(!j)return ESP_ERR_NO_MEM;
 xSemaphoreTake(lock,portMAX_DELAY);
 cJSON_AddBoolToObject(j,"enabled",config.enabled);cJSON_AddNumberToObject(j,"gpio",config.gpio);
 cJSON_AddNumberToObject(j,"brightness",config.brightness);cJSON_AddBoolToObject(j,"inverted",config.inverted);
 cJSON_AddBoolToObject(j,"active",routed>=0);cJSON_AddBoolToObject(j,"conflict",conflict);
 cJSON_AddNumberToObject(j,"frequency_hz",5000);cJSON_AddNumberToObject(j,"duty",lcd_backlight_duty(&config));
 cJSON *pins=cJSON_AddArrayToObject(j,"lcd_pins");for(unsigned i=0;i<5;i++)cJSON_AddItemToArray(pins,cJSON_CreateNumber(display_pins[i]));
 xSemaphoreGive(lock);
 char *text=cJSON_PrintUnformatted(j);cJSON_Delete(j);if(!text)return ESP_ERR_NO_MEM;
 httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_sendstr(r,text);free(text);return e;
}
static esp_err_t api(httpd_req_t *r){
 if(r->method==HTTP_GET)return send_json(r);
 if(!r->content_len||r->content_len>512){httpd_resp_set_hdr(r,"Connection","close");return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Expected backlight JSON settings");}
 char body[513];unsigned n=0;
 while(n<r->content_len){int got=httpd_req_recv(r,body+n,r->content_len-n);if(got<=0)return ESP_FAIL;n+=got;}
 body[n]=0;cJSON *j=cJSON_ParseWithLengthOpts(body,n+1,NULL,true);
 cJSON *enable=cJSON_GetObjectItemCaseSensitive(j,"enabled"),*pin=cJSON_GetObjectItemCaseSensitive(j,"gpio"),*level=cJSON_GetObjectItemCaseSensitive(j,"brightness"),*invert=cJSON_GetObjectItemCaseSensitive(j,"inverted");
 bool valid=cJSON_IsObject(j)&&cJSON_IsBool(enable)&&cJSON_IsBool(invert)&&cJSON_IsNumber(pin)&&cJSON_IsNumber(level)&&pin->valuedouble==(double)pin->valueint&&level->valuedouble==(double)level->valueint&&level->valuedouble>=0&&level->valuedouble<=100;
 lcd_backlight_config next={.version=1};
 if(valid){next.enabled=cJSON_IsTrue(enable);next.inverted=cJSON_IsTrue(invert);next.gpio=pin->valueint;next.brightness=level->valueint;}
 cJSON_Delete(j);
 if(!valid||!lcd_backlight_valid(&next,display_pins))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Use GPIO21/47/48, brightness 0-100 and boolean flags. Enabled GPIO must not be used by the LCD.");
 xSemaphoreTake(lock,portMAX_DELAY);esp_err_t e=apply(&next);
 if(e==ESP_OK){
  nvs_handle_t store;e=nvs_open("backlight",NVS_READWRITE,&store);
  if(e==ESP_OK){e=nvs_set_blob(store,"settings",&next,sizeof(next));if(e==ESP_OK)e=nvs_commit(store);nvs_close(store);}
 }
 if(e==ESP_OK){config=next;conflict=false;}else (void)apply(&config);
 xSemaphoreGive(lock);
 if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Could not apply/save backlight settings");
 return send_json(r);
}
static esp_err_t page(httpd_req_t *r){httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,page_start,page_end-page_start);}
void lcd_backlight_register(httpd_handle_t h){
 const httpd_uri_t routes[]={
  {.uri="/backlight",.method=HTTP_GET,.handler=page},
  {.uri="/api/backlight",.method=HTTP_GET,.handler=api},
  {.uri="/api/backlight",.method=HTTP_POST,.handler=api}};
 for(unsigned i=0;i<sizeof(routes)/sizeof(routes[0]);i++)ESP_ERROR_CHECK(httpd_register_uri_handler(h,&routes[i]));
}
