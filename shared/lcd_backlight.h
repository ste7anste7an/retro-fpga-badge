#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_http_server.h"
typedef struct {
 uint32_t version;
 int32_t gpio;
 uint32_t brightness;
 uint8_t enabled,inverted,reserved[2];
} lcd_backlight_config;
bool lcd_backlight_valid(const lcd_backlight_config *c,const int lcd_pins[5]);
unsigned lcd_backlight_duty(const lcd_backlight_config *c);
void lcd_backlight_init(const int lcd_pins[5]);
void lcd_backlight_register(httpd_handle_t server);
bool lcd_backlight_lcd_conflict(const int lcd_pins[5]);
