#pragma once
#include <stdbool.h>
#include <stdint.h>
#define GB_LCD_WIDTH 320
#define GB_LCD_HEIGHT 240
#define GB_LCD_IMAGE_WIDTH 266
#define GB_LCD_IMAGE_X ((GB_LCD_WIDTH-GB_LCD_IMAGE_WIDTH)/2)
#define GB_LCD_BAND_ROWS 8
// Native Game Boy low-first packed shades -> ILI9341 RGB565, MSB first.
void gb_lcd_render_band(const uint8_t frame[5760],bool ready,unsigned y,uint8_t out[GB_LCD_IMAGE_WIDTH*GB_LCD_BAND_ROWS*2]);
