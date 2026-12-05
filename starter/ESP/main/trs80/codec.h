#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
// Portable Model I Level II 500-baud cassette codec, MSB first.
// Each bit has a clock pulse; a set bit has an additional pulse 1 ms later.
typedef struct {uint16_t pending;bool synced;} cas_encoder;
size_t cas_encode(cas_encoder *state,uint8_t byte,uint16_t out[16]);
typedef struct {bool half,synced;uint8_t shift,bits;} cas_decoder;
bool cas_decode(cas_decoder *state,uint16_t interval,uint8_t *byte);
bool trs80_key(uint8_t ascii,uint8_t rows[8]);
void trs80_render_row(const uint8_t *vram,unsigned row,bool wide,uint16_t *pixels);
