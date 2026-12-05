#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/spi_master.h"
#define REG_RUN 0xf000
#define REG_PORT_FF 0xf001
#define REG_ID 0xf002
#define REG_AUDIO_VOLUME 0xf005
#define REG_KEYS 0xf010
#define REG_PLAY 0xf020
#define REG_TAPE_RESET 0xf021
#define REG_PLAY_FREE 0xf022
#define REG_REC_COUNT 0xf023
#define REG_TAPE_STATUS 0xf024
#define REG_RECORD 0xf030
void machine_init(void);
esp_err_t machine_read(uint16_t addr, void *data, size_t size);
esp_err_t machine_write(uint16_t addr, const void *data, size_t size);
esp_err_t machine_set(uint16_t addr, uint8_t value);
esp_err_t machine_get(uint16_t addr, uint8_t *value);
void machine_boot(void);
void display_init(void);
void display_task(void *arg);
void console_task(void *arg);
void tape_task(void *arg);
esp_err_t tape_play(const char *name);
esp_err_t tape_record(const char *name);
void tape_stop(void);
bool storage_path(const char *name, char *out, size_t capacity);
void keyboard_web_set(const uint8_t rows[8]);

void tape_message(char *out,size_t capacity);

void keyboard_gamepad_set(const uint8_t rows[8]);
