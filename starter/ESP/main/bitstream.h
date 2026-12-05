#ifndef BITSTREAM_H
#define BITSTREAM_H

#include "esp_err.h"
#include <stddef.h>
#include "driver/gpio.h"

#define PIN_DCLK       GPIO_NUM_4
#define PIN_DATA0      GPIO_NUM_5
#define PIN_NCONFIG    GPIO_NUM_6
#define PIN_NSTATUS    GPIO_NUM_7
#define PIN_CONF_DONE  GPIO_NUM_8
#define PIN_CORE_POWER GPIO_NUM_16
#define PIN_OSC_ENABLE GPIO_NUM_18

#define SUPPLY_STABALIZATION_WAIT_MS 50
#define NCONFIG_WAIT_MS              50
#define NSTATUS_WAIT_TIMEOUT_MS      100
#define CONF_DONE_WAIT_TIMEOUT_MS    100
#define INITIALIZATION_WAIT_MS       10

void bitstream_init();
esp_err_t upload(char *bitsteam, size_t size);

esp_err_t bitstream_release(void);
#endif // BITSTREAM_H
