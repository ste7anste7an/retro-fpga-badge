#include "machine.h"
#include "display.h"
#include "settings.h"
#include "bitstream.h"
#include "esp_spiffs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
extern const uint8_t bits_start[] asm("_binary_gameboy_bin_start");
extern const uint8_t bits_end[] asm("_binary_gameboy_bin_end");
void app_main(void){
 settings_init();bitstream_init();ESP_ERROR_CHECK(upload((char*)bits_start,bits_end-bits_start));ESP_ERROR_CHECK(bitstream_release());
 machine_init();
 esp_vfs_spiffs_conf_t fs={.base_path="/tapes",.partition_label="tapes",.max_files=4,.format_if_mount_failed=false};
 if(esp_vfs_spiffs_register(&fs)!=ESP_OK)ESP_LOGW("gameboy","ROM storage unavailable; built-in demo still works");
 char name[49];size_t size=sizeof(name);nvs_handle_t n;bool loaded=false;
 if(nvs_open("gameboy",NVS_READONLY,&n)==ESP_OK){if(nvs_get_str(n,"last_rom",name,&size)==ESP_OK)loaded=game_load(name)==ESP_OK;nvs_close(n);}
 if(!loaded)ESP_ERROR_CHECK(game_demo());
 gb_display_init();configASSERT(xTaskCreate(gb_display_task,"gb_tft",4096,NULL,3,NULL)==pdPASS);
 web_start();configASSERT(xTaskCreate(keyboard_task,"gb_keys",4096,NULL,5,NULL)==pdPASS);
}
