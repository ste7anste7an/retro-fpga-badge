#include <stdint.h>
#include "emulator_launcher.h"
#include "bitstream.h"
#include "esp_spiffs.h"
#include "esp_log.h"
extern const uint8_t trs_start[] asm("_binary_trs80_bin_start");
extern const uint8_t trs_end[] asm("_binary_trs80_bin_end");
extern const uint8_t gb_start[] asm("_binary_gameboy_bin_start");
extern const uint8_t gb_end[] asm("_binary_gameboy_bin_end");
void trs80_start(void);
void gameboy_start(void);
void app_main(void){
 emulator_kind boot=launcher_init();
 const uint8_t *start=boot==EMULATOR_TRS80?trs_start:gb_start;
 const uint8_t *end=boot==EMULATOR_TRS80?trs_end:gb_end;
 ESP_LOGI("launcher","Booting %s (%u-byte FPGA image)",launcher_name(boot),(unsigned)(end-start));
 bitstream_init();
 ESP_ERROR_CHECK(upload((char*)start,end-start));
 ESP_ERROR_CHECK(bitstream_release());
 esp_vfs_spiffs_conf_t fs={.base_path="/tapes",.partition_label="tapes",.max_files=4,.format_if_mount_failed=false};
 esp_err_t e=esp_vfs_spiffs_register(&fs);
 if(e!=ESP_OK)ESP_LOGW("launcher","Shared storage unavailable (%s); no formatting attempted",esp_err_to_name(e));
 if(boot==EMULATOR_TRS80)trs80_start();else gameboy_start();
}
