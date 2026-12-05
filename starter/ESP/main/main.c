#include "trs80/machine.h"
#include "trs80/settings.h"
#include "trs80/debugger.h"
#include "bitstream.h"
#include "esp_spiffs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
extern const char bitstream_start[] asm("_binary_trs80_bin_start");
extern const char bitstream_end[] asm("_binary_trs80_bin_end");
void app_main(void){
 settings_init();
 bitstream_init();
 ESP_ERROR_CHECK(upload((char*)bitstream_start,bitstream_end-bitstream_start));
 ESP_ERROR_CHECK(bitstream_release()); // SPI3 is reused for the LCD on different pins.
 machine_init();debugger_init();
 esp_vfs_spiffs_conf_t fs={.base_path="/tapes",.partition_label="tapes",.max_files=4,.format_if_mount_failed=false};
 esp_err_t err=esp_vfs_spiffs_register(&fs);
 if(err!=ESP_OK){ESP_LOGE("trs80","Tape filesystem not mounted (%s); flash tapes partition image",esp_err_to_name(err));}
 machine_boot();tape_stop();keyboard_init();display_init();
 web_start();
 configASSERT(xTaskCreate(tape_task,"cassette",4096,NULL,8,NULL)==pdPASS);
 configASSERT(xTaskCreate(display_task,"screen",6144,NULL,3,NULL)==pdPASS);
 configASSERT(xTaskCreate(console_task,"uart_console",6144,NULL,4,NULL)==pdPASS);
}
