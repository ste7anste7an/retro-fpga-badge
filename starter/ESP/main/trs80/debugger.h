#pragma once
#include "machine.h"
#include "cJSON.h"
void debugger_init(void);
esp_err_t debugger_control(const char *action,uint16_t address,bool enabled);
cJSON *debugger_state(uint16_t memory_address,uint16_t disasm_address,bool follow_pc);
esp_err_t debugger_fast_load(const char *name,char *message,size_t capacity);
esp_err_t debugger_poke(uint16_t address,const uint8_t *bytes,size_t size);
