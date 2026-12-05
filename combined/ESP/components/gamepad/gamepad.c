#include "gamepad.h"
#include "pad_hid.h"
#include "pad_peer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gattc_api.h"
#include "esp_hidh.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "nvs.h"
#define DEVICES 16
static const char *TAG="gamepad";
static SemaphoreHandle_t lock,scan_done,scan_params;
static QueueHandle_t commands;
static pad_config config;
static pad_hid parser;
static pad_tokens active;
static void (*inject_keys)(uint8_t,const uint8_t[8]);
static unsigned profile;
static esp_err_t (*register_get)(uint16_t,uint8_t*);
static esp_err_t (*register_set)(uint16_t,uint8_t);
static bool ready,connected,busy,learning,neutral_gate=true,auto_connect;
static uint32_t press_seq;
static int64_t learning_until;
static uint16_t last_press;
static char message[128]="Not connected. Select D mode on the Q36, then scan.";
static esp_hidh_dev_t *device;
typedef pad_peer candidate;
static candidate candidates[DEVICES],peer;
static unsigned count;
static bool have_peer;
typedef struct {unsigned action;candidate target;} command;
enum {SCAN=1,CONNECT,DISCONNECT,FORGET};
extern const char page_start[] asm("_binary_gamepad_html_start");
extern const char page_end[] asm("_binary_gamepad_html_end");
#define TAKE() xSemaphoreTake(lock,portMAX_DELAY)
#define GIVE() xSemaphoreGive(lock)
static void set_message(const char *s){TAKE();snprintf(message,sizeof(message),"%s",s);GIVE();}
static bool any_tokens(const pad_tokens *t){for(unsigned i=0;i<PAD_WORDS;i++)if(t->bits[i])return true;return false;}
void gamepad_release(void){TAKE();memset(&active,0,sizeof(active));neutral_gate=true;GIVE();}
static esp_err_t save_blob(const char *key,const void *data,size_t size){
 nvs_handle_t n;esp_err_t e=nvs_open("gamepad",NVS_READWRITE,&n);if(e!=ESP_OK)return e;
 e=nvs_set_blob(n,key,data,size);if(e==ESP_OK)e=nvs_commit(n);nvs_close(n);return e;
}
static void address_string(const uint8_t *a,char out[18]){snprintf(out,18,"%02X:%02X:%02X:%02X:%02X:%02X",a[0],a[1],a[2],a[3],a[4],a[5]);}
static void input_event(void *arg,esp_event_base_t base,int32_t id,void *data){
 (void)arg;(void)base;esp_hidh_event_data_t *e=data;
 if(id==ESP_HIDH_OPEN_EVENT){
  if(e->open.status!=ESP_OK){set_message("BLE HID connection failed. Try D mode and pair again.");return;}
  size_t maps=0;esp_hid_raw_report_map_t *raw=NULL;
  esp_err_t result=esp_hidh_dev_report_maps_get(e->open.dev,&maps,&raw);
  TAKE();pad_hid_reset(&parser);memset(&active,0,sizeof(active));neutral_gate=true;
  unsigned parsed=0;
  if(result==ESP_OK)for(size_t i=0;i<maps&&i<8;i++)if(pad_hid_descriptor(&parser,i,raw[i].data,raw[i].len))parsed++;
  device=e->open.dev;connected=true;
  const uint8_t *a=esp_hidh_dev_bda_get(device);if(a)memcpy(peer.address,a,6);
  const char *name=esp_hidh_dev_name_get(device);if(name)snprintf(peer.name,sizeof(peer.name),"%s",name);
  have_peer=true;
  snprintf(message,sizeof(message),parsed?"Connected. Release all controls, then test or learn buttons.":"Connected, but no supported HID input fields. Try another controller mode.");
  candidate saved=peer;GIVE();
  esp_err_t stored=save_blob("peer",&saved,sizeof(saved));
  if(stored!=ESP_OK)ESP_LOGW(TAG,"Peer could not be saved: %s",esp_err_to_name(stored));
  ESP_LOGI(TAG,"Connected: %s; %u report map(s), %u parsed",saved.name,(unsigned)maps,parsed);
 }else if(id==ESP_HIDH_INPUT_EVENT){
  TAKE();pad_tokens next={0};
  if(connected&&e->input.dev==device&&pad_hid_input(&parser,e->input.map_index,e->input.report_id,e->input.data,e->input.length,&next)){
   unsigned first=0;
   for(unsigned token=1;token<PAD_TOKEN_LIMIT;token++)if(pad_has(&next,token)&&!pad_has(&active,token)){first=token;break;}
   if(first){last_press=first;press_seq++;}
   active=next;if(!any_tokens(&active))neutral_gate=false;
  }
  GIVE();
 }else if(id==ESP_HIDH_CLOSE_EVENT){
  TAKE();if(device==e->close.dev){device=NULL;connected=false;memset(&active,0,sizeof(active));neutral_gate=true;snprintf(message,sizeof(message),"Disconnected. Saved controller will reconnect when advertising.");}GIVE();
  // ESP-IDF 6 frees the device in its registered postprocess handler.
 }
}
static void scan_result(esp_ble_gap_cb_param_t *e){
 if(e->scan_rst.search_evt==ESP_GAP_SEARCH_INQ_CMPL_EVT){xSemaphoreGive(scan_done);return;}
 if(e->scan_rst.search_evt!=ESP_GAP_SEARCH_INQ_RES_EVT)return;
 uint16_t adv_len=e->scan_rst.adv_data_len+e->scan_rst.scan_rsp_len;
 uint8_t len=0,*name=esp_ble_resolve_adv_data_by_type(e->scan_rst.ble_adv,adv_len,ESP_BLE_AD_TYPE_NAME_CMPL,&len);
 if(!name)name=esp_ble_resolve_adv_data_by_type(e->scan_rst.ble_adv,adv_len,ESP_BLE_AD_TYPE_NAME_SHORT,&len);
 char text[40]={0};if(name){unsigned n=len<39?len:39;memcpy(text,name,n);}
 bool hid=false;uint8_t size=0;
 uint8_t *uuids=esp_ble_resolve_adv_data_by_type(e->scan_rst.ble_adv,adv_len,ESP_BLE_AD_TYPE_16SRV_CMPL,&size);
 if(!uuids)uuids=esp_ble_resolve_adv_data_by_type(e->scan_rst.ble_adv,adv_len,ESP_BLE_AD_TYPE_16SRV_PART,&size);
 if(uuids)for(unsigned i=0;i+1<size;i+=2)if(uuids[i]==0x12&&uuids[i+1]==0x18)hid=true;
 // Names can arrive only in the scan response; keep unnamed HID candidates.
 if(!hid&&!strstr(text,"Q36")&&!strstr(text,"ShanWan")&&!strstr(text,"SHANWAN")&&!strstr(text,"Xbox")&&!strstr(text,"XBOX"))return;
 TAKE();unsigned i=0;for(;i<count;i++)if(!memcmp(candidates[i].address,e->scan_rst.bda,6))break;
 if(i<DEVICES){
  if(i==count){candidates[i]=(candidate){0};count++;}
  memcpy(candidates[i].address,e->scan_rst.bda,6);candidates[i].type=e->scan_rst.ble_addr_type;
  candidates[i].rssi=e->scan_rst.rssi;candidates[i].hid|=hid;
  if(text[0])snprintf(candidates[i].name,sizeof(candidates[i].name),"%s",text);
 }GIVE();
}
static void gap_event(esp_gap_ble_cb_event_t event,esp_ble_gap_cb_param_t *e){
 if(event==ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT){xSemaphoreGive(scan_params);}
 else if(event==ESP_GAP_BLE_SCAN_RESULT_EVT)scan_result(e);
 else if(event==ESP_GAP_BLE_SEC_REQ_EVT){
  TAKE();bool accept=have_peer&&!memcmp(peer.address,e->ble_security.ble_req.bd_addr,6);GIVE();
  esp_ble_gap_security_rsp(e->ble_security.ble_req.bd_addr,accept);
 }else if(event==ESP_GAP_BLE_NC_REQ_EVT){
  esp_ble_confirm_reply(e->ble_security.key_notif.bd_addr,false);
  set_message("Controller requests numeric confirmation; use the Q36's D mode.");
 }else if(event==ESP_GAP_BLE_PASSKEY_REQ_EVT){
  esp_ble_passkey_reply(e->ble_security.ble_req.bd_addr,false,0);
  set_message("Controller requires a passkey; use the Q36's D mode.");
 }else if(event==ESP_GAP_BLE_AUTH_CMPL_EVT&&!e->ble_security.auth_cmpl.success){
  set_message("BLE pairing failed. Forget the controller and pair again in D mode.");
 }
}
static esp_err_t bluetooth_init(void){
 if(ready)return ESP_OK;
 esp_bt_controller_config_t cfg=BT_CONTROLLER_INIT_CONFIG_DEFAULT();
 esp_err_t e=esp_bt_controller_init(&cfg);if(e!=ESP_OK)return e;
 e=esp_bt_controller_enable(ESP_BT_MODE_BLE);if(e!=ESP_OK)return e;
 e=esp_bluedroid_init();if(e!=ESP_OK)return e;
 e=esp_bluedroid_enable();if(e!=ESP_OK)return e;
 e=esp_ble_gap_register_callback(gap_event);if(e!=ESP_OK)return e;
 e=esp_ble_gattc_register_callback(esp_hidh_gattc_event_handler);if(e!=ESP_OK)return e;
 uint8_t auth=ESP_LE_AUTH_BOND,io=ESP_IO_CAP_NONE,keys=ESP_BLE_ENC_KEY_MASK|ESP_BLE_ID_KEY_MASK,max_key=16;
 e=esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE,&auth,1);if(e!=ESP_OK)return e;
 e=esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE,&io,1);if(e!=ESP_OK)return e;
 e=esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY,&keys,1);if(e!=ESP_OK)return e;
 e=esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY,&keys,1);if(e!=ESP_OK)return e;
 e=esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE,&max_key,1);if(e!=ESP_OK)return e;
 esp_hidh_config_t hid={.callback=input_event,.event_stack_size=6144};
 e=esp_hidh_init(&hid);if(e!=ESP_OK)return e;
 esp_ble_scan_params_t params={.scan_type=BLE_SCAN_TYPE_ACTIVE,.own_addr_type=BLE_ADDR_TYPE_PUBLIC,
  .scan_filter_policy=BLE_SCAN_FILTER_ALLOW_ALL,.scan_interval=0x80,.scan_window=0x30,.scan_duplicate=BLE_SCAN_DUPLICATE_DISABLE};
 e=esp_ble_gap_set_scan_params(&params);if(e!=ESP_OK)return e;
 if(xSemaphoreTake(scan_params,pdMS_TO_TICKS(3000))!=pdTRUE)return ESP_ERR_TIMEOUT;
 TAKE();ready=true;GIVE();ESP_LOGI(TAG,"BLE HID host ready; free heap %u",(unsigned)esp_get_free_heap_size());return ESP_OK;
}
static void publisher(void *arg){
 (void)arg;uint8_t old_gb=0,old_rows[8]={0};pad_repeat repeat={0};
 while(1){
  uint8_t gb=0,rows[8]={0};int direction=0;TAKE();
  if(learning&&esp_timer_get_time()>learning_until){learning=false;neutral_gate=neutral_gate||any_tokens(&active);}
  if(connected&&!learning&&!neutral_gate){pad_map(&config,&active,profile,&gb,rows);direction=pad_volume_direction(&config,&active,profile);}
  GIVE();
  if(gb!=old_gb||memcmp(rows,old_rows,8)){
   inject_keys(gb,rows);old_gb=gb;memcpy(old_rows,rows,8);
  }
  int step=pad_repeat_step(&repeat,direction,esp_timer_get_time());
  if(step){
   uint8_t gain=0;esp_err_t e=register_get(0xf005,&gain);
   if(e==ESP_OK){uint8_t next=pad_gain_step(gain,step);if(next!=gain)e=register_set(0xf005,next);}
   if(e!=ESP_OK)ESP_LOGW(TAG,"Gamepad volume adjustment failed: %s",esp_err_to_name(e));
  }
  vTaskDelay(pdMS_TO_TICKS(15));
 }
}
static void manager(void *arg){
 (void)arg;vTaskDelay(pdMS_TO_TICKS(2500));int64_t next_auto=0;
 while(1){
  command cmd={0};bool got=xQueueReceive(commands,&cmd,pdMS_TO_TICKS(1000))==pdTRUE;
  TAKE();bool should_auto=auto_connect&&have_peer&&!connected&&!busy&&esp_timer_get_time()>=next_auto;
  if(!got&&should_auto){cmd.action=SCAN;busy=true;}GIVE();
  if(!cmd.action)continue;
  esp_err_t e=bluetooth_init();
  if(e!=ESP_OK){set_message("Bluetooth could not start; reboot the badge and retry.");ESP_LOGE(TAG,"BLE initialization: %s",esp_err_to_name(e));TAKE();busy=false;auto_connect=false;GIVE();continue;}
  if(cmd.action==SCAN){
   TAKE();count=0;memset(candidates,0,sizeof(candidates));GIVE();
   set_message("Scanning for BLE HID gamepads (8 seconds)...");
   xSemaphoreTake(scan_done,0);e=esp_ble_gap_start_scanning(8);
   if(e==ESP_OK&&xSemaphoreTake(scan_done,pdMS_TO_TICKS(11000))!=pdTRUE){esp_ble_gap_stop_scanning();e=ESP_ERR_TIMEOUT;}
   TAKE();bool found=false;candidate target={0};
   int match=auto_connect&&have_peer?pad_peer_find(&peer,candidates,count):-1;
   if(match>=0){target=candidates[match];found=true;}
   if(match==-2)snprintf(message,sizeof(message),"Multiple matching Q36 controllers found. Select yours to reconnect.");
   else if(auto_connect&&have_peer&&!found)snprintf(message,sizeof(message),"Saved controller not advertising. Turn it on in D game mode; reconnect will retry automatically.");
   else snprintf(message,sizeof(message),"Scan finished: %u candidate(s). Select your controller.",count);
   GIVE();
   if(found){cmd.action=CONNECT;cmd.target=target;}
  }
  if(cmd.action==CONNECT){
   TAKE();peer=cmd.target;have_peer=true;auto_connect=true;GIVE();set_message("Connecting to BLE HID gamepad...");
   esp_hidh_dev_t *opened=esp_hidh_dev_open(cmd.target.address,ESP_HID_TRANSPORT_BLE,cmd.target.type);
   if(!opened)set_message("Connection failed. Put the controller in D mode and press Pair, then scan.");
  }else if(cmd.action==DISCONNECT||cmd.action==FORGET){
   TAKE();auto_connect=false;esp_hidh_dev_t *d=device;
   if(d)esp_hidh_dev_close(d);
   candidate old=peer;memset(&active,0,sizeof(active));neutral_gate=true;
   if(cmd.action==FORGET){have_peer=false;memset(&peer,0,sizeof(peer));}GIVE();
   if(cmd.action==FORGET){
    nvs_handle_t n;if(nvs_open("gamepad",NVS_READWRITE,&n)==ESP_OK){nvs_erase_key(n,"peer");nvs_commit(n);nvs_close(n);}
    esp_ble_remove_bond_device(old.address);set_message("Controller forgotten. Button mappings are kept.");
   }else set_message("Disconnected; automatic reconnect stopped until Connect or next boot.");
  }
  TAKE();busy=false;GIVE();next_auto=esp_timer_get_time()+15000000;
 }
}
void gamepad_start(unsigned selected,void (*inject)(uint8_t,const uint8_t[8]),esp_err_t (*reg_get)(uint16_t,uint8_t*),esp_err_t (*reg_set)(uint16_t,uint8_t)){
 profile=selected;inject_keys=inject;register_get=reg_get;register_set=reg_set;lock=xSemaphoreCreateMutex();scan_done=xSemaphoreCreateBinary();scan_params=xSemaphoreCreateBinary();commands=xQueueCreate(4,sizeof(command));
 configASSERT(lock&&scan_done&&scan_params&&commands);pad_defaults(&config);
 bool migrated=false;nvs_handle_t n;
 if(nvs_open("gamepad",NVS_READONLY,&n)==ESP_OK){
  pad_config saved={0};size_t size=sizeof(saved);
  if(nvs_get_blob(n,"settings",&saved,&size)==ESP_OK){
   pad_config decoded;if(pad_config_decode(&saved,size,&decoded)){config=decoded;migrated=size!=sizeof(config);}
  }
  size=sizeof(peer);if(nvs_get_blob(n,"peer",&peer,&size)==ESP_OK&&size==sizeof(peer)&&peer.type<=3){have_peer=true;auto_connect=true;}
  nvs_close(n);
 }
 if(migrated){esp_err_t e=save_blob("settings",&config,sizeof(config));if(e!=ESP_OK)ESP_LOGW(TAG,"Updated gamepad settings could not be saved: %s",esp_err_to_name(e));}
 configASSERT(xTaskCreate(publisher,"pad_keys",3072,NULL,4,NULL)==pdPASS);
 configASSERT(xTaskCreate(manager,"pad_ble",6144,NULL,2,NULL)==pdPASS);
}
static esp_err_t json_response(httpd_req_t *r,cJSON *j){
 if(!j)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Out of memory");
 char *text=cJSON_PrintUnformatted(j);cJSON_Delete(j);if(!text)return ESP_ERR_NO_MEM;
 httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t e=httpd_resp_sendstr(r,text);free(text);return e;
}
static cJSON *read_json(httpd_req_t *r){
 if(!r->content_len||r->content_len>2048){httpd_resp_set_hdr(r,"Connection","close");return NULL;}
 char *body=malloc(r->content_len+1);if(!body)return NULL;unsigned off=0;
 while(off<r->content_len){int n=httpd_req_recv(r,body+off,r->content_len-off);if(n<=0){free(body);return NULL;}off+=n;}
 body[off]=0;cJSON *j=cJSON_ParseWithLengthOpts(body,off+1,NULL,true);free(body);return j;
}
static cJSON *config_json(const pad_config *c){
 cJSON *j=cJSON_CreateObject();if(!j)return NULL;cJSON_AddBoolToObject(j,"enabled",c->enabled);
 cJSON *b=cJSON_AddArrayToObject(j,"bindings"),*maps=cJSON_AddArrayToObject(j,"maps");
 for(unsigned i=0;i<PAD_CONTROLS;i++)cJSON_AddItemToArray(b,cJSON_CreateNumber(c->binding[i]));
 for(unsigned p=0;p<2;p++){
  cJSON *map=cJSON_CreateArray();cJSON_AddItemToArray(maps,map);
  for(unsigned i=0;i<PAD_CONTROLS;i++){cJSON *row=cJSON_CreateArray();cJSON_AddItemToArray(map,row);for(unsigned k=0;k<2;k++)cJSON_AddItemToArray(row,cJSON_CreateNumber(c->target[p][i][k]));}
 }
 return j;
}
static bool integer(const cJSON *j,unsigned limit,unsigned *out){
 if(!cJSON_IsNumber(j)||j->valuedouble<0||j->valuedouble>limit||j->valuedouble!=(double)j->valueint)return false;
 *out=j->valueint;return true;
}
static esp_err_t settings_api(httpd_req_t *r){
 if(r->method==HTTP_GET){
  TAKE();pad_config c=config;GIVE();cJSON *j=config_json(&c);if(!j)return json_response(r,NULL);
  cJSON *names=cJSON_AddArrayToObject(j,"controls");for(unsigned i=0;i<PAD_CONTROLS;i++)cJSON_AddItemToArray(names,cJSON_CreateString(pad_control_names[i]));
  pad_config defaults;pad_defaults(&defaults);cJSON_AddItemToObject(j,"defaults",config_json(&defaults));
  cJSON_AddNumberToObject(j,"active_profile",profile);return json_response(r,j);
 }
 cJSON *j=read_json(r),*enabled=cJSON_GetObjectItemCaseSensitive(j,"enabled"),*bindings=cJSON_GetObjectItemCaseSensitive(j,"bindings"),*maps=cJSON_GetObjectItemCaseSensitive(j,"maps");
 pad_config c={.version=PAD_CONFIG_VERSION};bool valid=cJSON_IsObject(j)&&cJSON_IsBool(enabled)&&cJSON_IsArray(bindings)&&cJSON_GetArraySize(bindings)==PAD_CONTROLS&&cJSON_IsArray(maps)&&cJSON_GetArraySize(maps)==2;
 c.enabled=cJSON_IsTrue(enabled);
 for(unsigned i=0;valid&&i<PAD_CONTROLS;i++){
  unsigned v=0;valid=integer(cJSON_GetArrayItem(bindings,i),PAD_TOKEN_LIMIT-1,&v);c.binding[i]=v;
  for(unsigned p=0;valid&&p<2;p++){
   cJSON *map=cJSON_GetArrayItem(maps,p),*row=cJSON_GetArrayItem(map,i);
   valid=cJSON_IsArray(map)&&cJSON_GetArraySize(map)==PAD_CONTROLS&&cJSON_IsArray(row)&&cJSON_GetArraySize(row)==2;
   for(unsigned k=0;valid&&k<2;k++){valid=integer(cJSON_GetArrayItem(row,k),255,&v)&&pad_target_valid(p,v);c.target[p][i][k]=v;}
  }
 }
 cJSON_Delete(j);
 if(!valid||!pad_config_valid(&c))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid gamepad mapping; nothing saved");
 esp_err_t e=save_blob("settings",&c,sizeof(c));if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Gamepad settings could not be saved");
 TAKE();config=c;learning=false;neutral_gate=neutral_gate||any_tokens(&active);GIVE();return json_response(r,config_json(&c));
}
static esp_err_t status_api(httpd_req_t *r){
 cJSON *j=cJSON_CreateObject();if(!j)return json_response(r,NULL);
 TAKE();cJSON_AddBoolToObject(j,"connected",connected);cJSON_AddBoolToObject(j,"busy",busy);cJSON_AddBoolToObject(j,"ble_ready",ready);cJSON_AddBoolToObject(j,"learning",learning);cJSON_AddBoolToObject(j,"waiting_for_release",neutral_gate);
 cJSON_AddStringToObject(j,"message",message);cJSON_AddStringToObject(j,"name",have_peer?peer.name:"");cJSON_AddBoolToObject(j,"saved_peer",have_peer);cJSON_AddBoolToObject(j,"auto_reconnect",auto_connect);
 if(have_peer){char saved_address[18];address_string(peer.address,saved_address);cJSON_AddStringToObject(j,"saved_address",saved_address);}
 cJSON_AddNumberToObject(j,"press_seq",press_seq);cJSON_AddNumberToObject(j,"last_press",last_press);
 cJSON *tokens=cJSON_AddArrayToObject(j,"tokens");for(unsigned i=1;i<PAD_TOKEN_LIMIT;i++)if(pad_has(&active,i))cJSON_AddItemToArray(tokens,cJSON_CreateNumber(i));
 cJSON *list=cJSON_AddArrayToObject(j,"devices");
 for(unsigned i=0;i<count;i++){char a[18];address_string(candidates[i].address,a);cJSON *d=cJSON_CreateObject();cJSON_AddNumberToObject(d,"index",i);cJSON_AddStringToObject(d,"name",candidates[i].name[0]?candidates[i].name:"Unnamed BLE HID");cJSON_AddStringToObject(d,"address",a);cJSON_AddNumberToObject(d,"rssi",candidates[i].rssi);cJSON_AddItemToArray(list,d);}
 GIVE();return json_response(r,j);
}
static esp_err_t command_api(httpd_req_t *r){
 cJSON *j=read_json(r),*a=cJSON_GetObjectItemCaseSensitive(j,"action");
 if(!cJSON_IsString(a)){cJSON_Delete(j);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Expected an action");}
 if(!strcmp(a->valuestring,"learn")||!strcmp(a->valuestring,"cancel_learn")){
  TAKE();learning=!strcmp(a->valuestring,"learn");learning_until=esp_timer_get_time()+30000000;neutral_gate=neutral_gate||any_tokens(&active);GIVE();cJSON_Delete(j);return status_api(r);
 }
 command cmd={0};
 if(!strcmp(a->valuestring,"scan"))cmd.action=SCAN;
 else if(!strcmp(a->valuestring,"connect")){
  unsigned index=0;cJSON *idx=cJSON_GetObjectItemCaseSensitive(j,"index");
  TAKE();if(integer(idx,DEVICES-1,&index)&&index<count){cmd.action=CONNECT;cmd.target=candidates[index];}GIVE();
 }else if(!strcmp(a->valuestring,"disconnect"))cmd.action=DISCONNECT;
 else if(!strcmp(a->valuestring,"forget"))cmd.action=FORGET;
 cJSON_Delete(j);if(!cmd.action)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid action or device index");
 TAKE();bool blocked=busy||(connected&&(cmd.action==SCAN||cmd.action==CONNECT));if(!blocked)busy=true;GIVE();
 if(blocked){httpd_resp_set_status(r,"409 Conflict");return httpd_resp_sendstr(r,"Finish the current operation or disconnect first");}
 if(xQueueSend(commands,&cmd,0)!=pdTRUE){TAKE();busy=false;GIVE();return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Controller command queue full");}
 return status_api(r);
}
static esp_err_t page(httpd_req_t *r){httpd_resp_set_type(r,"text/html");httpd_resp_set_hdr(r,"Cache-Control","no-store");return httpd_resp_send(r,page_start,page_end-page_start);}
void gamepad_register(httpd_handle_t h){
 const httpd_uri_t routes[]={
  {.uri="/gamepad",.method=HTTP_GET,.handler=page},
  {.uri="/api/gamepad/config",.method=HTTP_GET,.handler=settings_api},
  {.uri="/api/gamepad/config",.method=HTTP_POST,.handler=settings_api},
  {.uri="/api/gamepad/status",.method=HTTP_GET,.handler=status_api},
  {.uri="/api/gamepad/command",.method=HTTP_POST,.handler=command_api}};
 for(unsigned i=0;i<sizeof(routes)/sizeof(routes[0]);i++)ESP_ERROR_CHECK(httpd_register_uri_handler(h,&routes[i]));
}
