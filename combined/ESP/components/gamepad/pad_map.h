#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define PAD_CONTROLS 14
#define PAD_CONFIG_VERSION 2
#define PAD_TOKEN_LIMIT 1024
#define PAD_WORDS (PAD_TOKEN_LIMIT/32)
typedef struct {uint32_t bits[PAD_WORDS];} pad_tokens;
typedef struct {
 uint32_t version;
 uint16_t binding[PAD_CONTROLS];
 uint8_t target[2][PAD_CONTROLS][2];
 uint8_t enabled;
} pad_config;
extern const char *const pad_control_names[PAD_CONTROLS];
void pad_defaults(pad_config *c);
bool pad_config_valid(const pad_config *c);
bool pad_config_decode(const void *blob,size_t size,pad_config *out);
bool pad_target_valid(unsigned profile,unsigned target);
void pad_map(const pad_config *c,const pad_tokens *tokens,unsigned profile,uint8_t *gb,uint8_t rows[8]);
static inline bool pad_has(const pad_tokens *t,unsigned n){return n<PAD_TOKEN_LIMIT&&(t->bits[n/32]&(1u<<(n%32)));}
static inline void pad_add(pad_tokens *t,unsigned n){if(n&&n<PAD_TOKEN_LIMIT)t->bits[n/32]|=1u<<(n%32);}
#define PAD_VOLUME_UP 240
#define PAD_VOLUME_DOWN 241
int pad_volume_direction(const pad_config *c,const pad_tokens *tokens,unsigned profile);
typedef struct {int direction;int64_t next_us;} pad_repeat;
int pad_repeat_step(pad_repeat *state,int direction,int64_t now_us);
uint8_t pad_gain_step(uint8_t gain,int direction);
