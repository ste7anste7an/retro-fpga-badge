#include "bitstream.h"
#include "logger.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static spi_device_handle_t fpga_spi;

void bitstream_init(){
    logger_log(BITSTREAM, "Initializing FPGA Config SPI bus");
    spi_bus_config_t buscfg = {
        .mosi_io_num = PIN_DATA0,
        .miso_io_num = -1,
        .sclk_io_num = PIN_DCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4096
    };
    ESP_ERROR_CHECK(spi_bus_initialize(
        SPI3_HOST,
        &buscfg,
        SPI_DMA_CH_AUTO
    ));

    logger_log(BITSTREAM, "Initializing FPGA Config SPI device");
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = -1,
        .queue_size = 1,
        .flags = SPI_DEVICE_HALFDUPLEX
    };
    ESP_ERROR_CHECK(spi_bus_add_device(
        SPI3_HOST,
        &devcfg,
        &fpga_spi
    ));

    logger_log(BITSTREAM, "Initializing FPGA Config GPIO");
    ESP_ERROR_CHECK(gpio_set_level(PIN_NCONFIG, 0));
    ESP_ERROR_CHECK(gpio_set_level(PIN_CORE_POWER, 0));
    ESP_ERROR_CHECK(gpio_set_level(PIN_OSC_ENABLE, 0));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_NCONFIG, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_CORE_POWER, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_OSC_ENABLE, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_NSTATUS, GPIO_MODE_INPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_CONF_DONE, GPIO_MODE_INPUT));

    ESP_ERROR_CHECK(gpio_set_level(PIN_CORE_POWER, 1));
    vTaskDelay(pdMS_TO_TICKS(SUPPLY_STABALIZATION_WAIT_MS));

    logger_log(BITSTREAM, "Initialization complete");
}

esp_err_t upload(char *bitstream, size_t size){
    if (bitstream == NULL || size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    logger_log(BITSTREAM, "Disabling oscillator");
    esp_err_t err = gpio_set_level(PIN_OSC_ENABLE, 0);
    if(err != ESP_OK){
        return err;
    }

    logger_log(BITSTREAM, "Clearing FPGA config");
    err = gpio_set_level(PIN_NCONFIG, 0);
    if(err != ESP_OK){
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(NCONFIG_WAIT_MS));
    err = gpio_set_level(PIN_NCONFIG, 1);
    if(err != ESP_OK){
        return err;
    }

    logger_log(BITSTREAM, "Waiting for FPGA to be ready");
    TickType_t started = xTaskGetTickCount();
    while (gpio_get_level(PIN_NSTATUS) == 0) {
        if ((xTaskGetTickCount() - started) >= pdMS_TO_TICKS(NSTATUS_WAIT_TIMEOUT_MS)) {
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(1);
    }

    size_t next_log = size;
    while (size > 0) {
        if (size <= next_log) {
            logger_log(BITSTREAM, "Programming FPGA (%zu bytes left)", size);
            next_log = size > 65536 ? size - 65536 : 0;
        }
        size_t chunk = size > 4096 ? 4096 : size;

        spi_transaction_t transaction = {
            .length = chunk * 8,
            .tx_buffer = bitstream,
        };
        esp_err_t err = spi_device_transmit(fpga_spi, &transaction);
        if (err != ESP_OK) {
            return err;
        }
        if (!gpio_get_level(PIN_NSTATUS)) {
            return ESP_FAIL;
        }

        bitstream += chunk;
        size -= chunk;
    }

    logger_log(BITSTREAM, "Waiting for FPGA to configure");
    started = xTaskGetTickCount();
    while (gpio_get_level(PIN_CONF_DONE) == 0) {
        if ((xTaskGetTickCount() - started) >= pdMS_TO_TICKS(CONF_DONE_WAIT_TIMEOUT_MS)) {
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(1);
        if (!gpio_get_level(PIN_NSTATUS)) {
            return ESP_FAIL;
        }
    }

    logger_log(BITSTREAM, "Sending startup DCLK pulses");
    spi_transaction_t startup = {
        .flags = SPI_TRANS_USE_TXDATA,
        .length = 8,
        .tx_data = { 0xFF },
    };
    err = spi_device_transmit(fpga_spi, &startup);
    if (err != ESP_OK) {
        return err;
    }

    logger_log(BITSTREAM, "Waiting for initialization");
    vTaskDelay(pdMS_TO_TICKS(INITIALIZATION_WAIT_MS) + 1);
    if (!gpio_get_level(PIN_NSTATUS) ||
        !gpio_get_level(PIN_CONF_DONE)) {
        return ESP_FAIL;
    }

    logger_log(BITSTREAM, "Enabling oscillator");
    err = gpio_set_level(PIN_OSC_ENABLE, 1);
    if(err != ESP_OK){
        return err;
    }

    logger_log(BITSTREAM, "FPGA programmed");
    return ESP_OK;
}

// Release configuration SPI before reusing SPI3 for the LCD.
esp_err_t bitstream_release(void){
    esp_err_t err=spi_bus_remove_device(fpga_spi);
    if(err!=ESP_OK) return err;
    return spi_bus_free(SPI3_HOST);
}
