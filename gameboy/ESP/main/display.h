#pragma once
#include <stdint.h>
void gb_display_init(void);
void gb_display_task(void *arg);

uint32_t gb_display_frames(void);
