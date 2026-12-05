#pragma once
#include "esp_http_server.h"
#include <stdint.h>
void gamepad_start(unsigned profile,void (*inject)(uint8_t gb,const uint8_t rows[8]),
 esp_err_t (*reg_get)(uint16_t,uint8_t*),esp_err_t (*reg_set)(uint16_t,uint8_t));
void gamepad_register(httpd_handle_t server);
void gamepad_release(void);
