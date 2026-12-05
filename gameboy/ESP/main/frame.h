#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "machine.h"
#define GB_SCREEN_PACKET_BYTES (GB_FRAME_BYTES+2)
void gb_frame_init(void);
void gb_frame_invalidate(void);
esp_err_t gb_frame_copy(uint8_t out[GB_SCREEN_PACKET_BYTES]);
