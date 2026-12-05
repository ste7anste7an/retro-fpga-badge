#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_http_server.h"
typedef enum { EMULATOR_GAMEBOY=0, EMULATOR_TRS80=1 } emulator_kind;
emulator_kind launcher_init(void);
const char *launcher_name(emulator_kind kind);
void launcher_set_shutdown(void (*fn)(void));
void launcher_register(httpd_handle_t server);
esp_err_t launcher_send_emulator_page(httpd_req_t *req,const char *page,size_t size);
esp_err_t launcher_network_apply(uint32_t *mode,char ssid[33],char password[64],char station[33],char secret[64]);
esp_err_t launcher_network_save(uint32_t mode,const char *ssid,const char *password,const char *station,const char *secret);
