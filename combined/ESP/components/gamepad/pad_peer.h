#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
// Keep the existing NVS peer layout unchanged.
typedef struct {uint8_t address[6],type;char name[40];int rssi;bool hid;} pad_peer;
// Exact address first; uniquely match a known Q36 by saved name OR address prefix.
// -1: no match, -2: multiple matching Q36 candidates (manual selection required).
int pad_peer_find(const pad_peer *saved,const pad_peer *found,size_t count);
