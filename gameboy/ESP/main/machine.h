#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#define GB_FRAME_BYTES 5760
void machine_init(void);
esp_err_t machine_read(uint16_t a,void *data,size_t size);
esp_err_t machine_write(uint16_t a,const void *data,size_t size);
esp_err_t machine_set(uint16_t a,uint8_t v);
esp_err_t machine_get(uint16_t a,uint8_t *v);
esp_err_t game_demo(void);
esp_err_t game_load(const char *name);
esp_err_t game_reset(void);
const char *game_name(void);
void web_keys(uint8_t keys);
void keyboard_task(void *arg);
bool rom_path(const char *name,char *path,size_t size);
bool rom_validate_file(const char *path);

void gamepad_keys(uint8_t keys);
