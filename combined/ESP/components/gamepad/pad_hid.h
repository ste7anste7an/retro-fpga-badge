#pragma once
#include "pad_map.h"
#define PAD_FIELDS 160
#define PAD_REPORTS 16
typedef struct {uint16_t offset,page,usage;int32_t min,max;uint8_t size,slot;bool array;} pad_field;
typedef struct {uint8_t map,id;uint16_t bits;pad_tokens active;} pad_report;
typedef struct {pad_field field[PAD_FIELDS];pad_report report[PAD_REPORTS];unsigned fields,reports;} pad_hid;
void pad_hid_reset(pad_hid *h);
bool pad_hid_descriptor(pad_hid *h,uint8_t map,const uint8_t *bytes,size_t size);
bool pad_hid_input(pad_hid *h,uint8_t map,uint8_t id,const uint8_t *bytes,size_t size,pad_tokens *out);
