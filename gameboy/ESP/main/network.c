#include "settings.h"
#include <stdio.h>
#include <string.h>
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
static EventGroupHandle_t events;
static esp_netif_t *station;
#define CONNECTED BIT0
#define FALLBACK BIT1
static void configure_ap(void){
 wifi_config_t ap={0};ap.ap.ssid_len=strlen(settings.ssid);
 memcpy(ap.ap.ssid,settings.ssid,ap.ap.ssid_len);
 memcpy(ap.ap.password,settings.password,strlen(settings.password));
 ap.ap.channel=1;ap.ap.max_connection=4;ap.ap.authmode=WIFI_AUTH_WPA2_PSK;
 ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&ap));
}
static void wifi_event(void *arg,esp_event_base_t base,int32_t id,void *data){
 (void)arg;
 if(base==WIFI_EVENT && id==WIFI_EVENT_STA_START){esp_wifi_connect();}
 else if(base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED){
  xEventGroupClearBits(events,CONNECTED);esp_wifi_connect();
 }else if(base==IP_EVENT && id==IP_EVENT_STA_GOT_IP){
  ip_event_got_ip_t *event=data;xEventGroupSetBits(events,CONNECTED);
  ESP_LOGI("gameboy","Station connected; open http://" IPSTR,IP2STR(&event->ip_info.ip));
 }
}
static void recovery_task(void *arg){
 (void)arg;TickType_t disconnected=xTaskGetTickCount();bool was_connected=false;
 while(1){
  EventBits_t bits=xEventGroupGetBits(events);bool connected=(bits&CONNECTED)!=0;
  if(connected){
   if(bits&FALLBACK){
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));xEventGroupClearBits(events,FALLBACK);
    ESP_LOGI("gameboy","Station connected; recovery AP disabled");
   }
   was_connected=true;disconnected=xTaskGetTickCount();
  }else{
   if(was_connected){disconnected=xTaskGetTickCount();was_connected=false;}
   if(!(bits&FALLBACK) && xTaskGetTickCount()-disconnected>=pdMS_TO_TICKS(30000)){
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    xEventGroupSetBits(events,FALLBACK);
    ESP_LOGW("gameboy","No station IP after 30 seconds; recovery Wi-Fi %s at http://192.168.4.1",settings.ssid);
   }
  }
  vTaskDelay(pdMS_TO_TICKS(1000));
 }
}
void network_status(char *mode,size_t ms,char *ip,size_t ips){
 EventBits_t bits=events?xEventGroupGetBits(events):0;
 const char *m=!settings.wifi_mode?"Access point":(bits&CONNECTED)?"Station":(bits&FALLBACK)?"Recovery AP":"Connecting";
 snprintf(mode,ms,"%s",m);
 if(settings.wifi_mode && (bits&CONNECTED)){
  esp_netif_ip_info_t info;ESP_ERROR_CHECK(esp_netif_get_ip_info(station,&info));
  snprintf(ip,ips,IPSTR,IP2STR(&info.ip));
 }else snprintf(ip,ips,"%s",(!settings.wifi_mode||(bits&FALLBACK))?"192.168.4.1":"");
}
void network_start(void){
 ESP_ERROR_CHECK(esp_netif_init());ESP_ERROR_CHECK(esp_event_loop_create_default());
 configASSERT(esp_netif_create_default_wifi_ap());station=esp_netif_create_default_wifi_sta();configASSERT(station);
 events=xEventGroupCreate();configASSERT(events);
 uint8_t mac[6];ESP_ERROR_CHECK(esp_read_mac(mac,ESP_MAC_WIFI_STA));
 char hostname[32];snprintf(hostname,sizeof(hostname),"gameboy-%02x%02x",mac[4],mac[5]);
 ESP_ERROR_CHECK(esp_netif_set_hostname(station,hostname));
 wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();ESP_ERROR_CHECK(esp_wifi_init(&init));
 // Interactive keyboard/video traffic should not wait for modem-sleep beacons.
 ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
 ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
 ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,NULL));
 ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,wifi_event,NULL));
 if(settings.wifi_mode){
  wifi_config_t sta={0};memcpy(sta.sta.ssid,settings.sta_ssid,strlen(settings.sta_ssid));
  memcpy(sta.sta.password,settings.sta_password,strlen(settings.sta_password));
  sta.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;sta.sta.pmf_cfg.capable=true;
  // Cache the recovery AP configuration before starting the radio. This
  // avoids briefly starting an unconfigured AP during a failed join.
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));configure_ap();
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA,&sta));ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_start());configASSERT(xTaskCreate(recovery_task,"wifi_recovery",4096,NULL,3,NULL)==pdPASS);
  ESP_LOGI("gameboy","Joining Wi-Fi %s (DHCP hostname %s)",settings.sta_ssid,hostname);
 }else{
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));configure_ap();ESP_ERROR_CHECK(esp_wifi_start());
  ESP_LOGI("gameboy","Wi-Fi %s; open http://192.168.4.1",settings.ssid);
 }
}
