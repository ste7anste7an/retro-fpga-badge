#include "machine.h"
#include "display.h"
#include "settings.h"
#include "emulator_launcher.h"
#include "gamepad.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
static void pad_input(uint8_t gb,const uint8_t rows[8]){(void)rows;gamepad_keys(gb);}
static void shutdown(void){
 gamepad_release();
 web_keys(0);ESP_ERROR_CHECK(machine_set(0xf005,0));
 ESP_ERROR_CHECK(machine_set(0xf000,0));
}
void gameboy_start(void){
 settings_init();machine_init();
 char name[49];size_t size=sizeof(name);nvs_handle_t n;bool loaded=false;
 if(nvs_open("gameboy",NVS_READONLY,&n)==ESP_OK){
  if(nvs_get_str(n,"last_rom",name,&size)==ESP_OK)loaded=game_load(name)==ESP_OK;
  nvs_close(n);
 }
 if(!loaded)ESP_ERROR_CHECK(game_demo());
 gb_display_init();
 configASSERT(xTaskCreate(gb_display_task,"gb_tft",4096,NULL,3,NULL)==pdPASS);
 gamepad_start(0,pad_input,machine_get,machine_set);
 launcher_set_shutdown(shutdown);web_start();
 configASSERT(xTaskCreate(keyboard_task,"gb_keys",4096,NULL,5,NULL)==pdPASS);
}
