#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
typedef struct {
 uint32_t version;
 int32_t sclk,mosi,cs,dc,rst,madctl;
 char ssid[33],password[64];
 uint32_t wifi_mode; // 0=AP, 1=station with AP fallback
 char sta_ssid[33],sta_password[64];
} trs_settings;
extern trs_settings settings;
void settings_init(void);
bool settings_valid(const trs_settings *s);
esp_err_t settings_save(const trs_settings *s);
void web_start(void);
void keyboard_init(void);
bool keyboard_send(uint8_t c);
void keyboard_clear(void);

bool settings_decode(const void *blob,size_t size,trs_settings *out);
void network_start(void);
void network_status(char *mode,size_t mode_size,char *ip,size_t ip_size);

void settings_import_lcd(trs_settings *dst,const trs_settings *src);
