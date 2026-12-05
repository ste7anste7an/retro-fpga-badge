#include "trs80/machine.h"
#include "trs80/settings.h"
#include "trs80/debugger.h"
#include "emulator_launcher.h"
#include "gamepad.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static void pad_input(uint8_t gb,const uint8_t rows[8]){(void)gb;keyboard_gamepad_set(rows);}
static void shutdown(void){
 gamepad_release();
 tape_stop();keyboard_clear();
 ESP_ERROR_CHECK(machine_set(REG_AUDIO_VOLUME,0));
 ESP_ERROR_CHECK(machine_set(REG_RUN,0));
}
void trs80_start(void){
 settings_init();machine_init();debugger_init();machine_boot();
 tape_stop();keyboard_init();display_init();
 gamepad_start(1,pad_input,machine_get,machine_set);
 launcher_set_shutdown(shutdown);web_start();
 configASSERT(xTaskCreate(tape_task,"cassette",4096,NULL,8,NULL)==pdPASS);
 configASSERT(xTaskCreate(display_task,"screen",6144,NULL,3,NULL)==pdPASS);
 configASSERT(xTaskCreate(console_task,"uart_console",6144,NULL,4,NULL)==pdPASS);
}
