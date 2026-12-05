configure_file("${CMAKE_CURRENT_LIST_DIR}/../../roms/setup-monitor.bin" "${CMAKE_CURRENT_BINARY_DIR}/model1-level2.bin" COPYONLY)
idf_component_register(
    SRCS "../../../shared/lcd_backlight.c" "../../../shared/backlight_policy.c" "logger.c" "bitstream.c" "main.c" "trs80/machine.c" "trs80/codec.c"
         "trs80/display.c" "trs80/tape.c" "trs80/console.c" "trs80/settings.c" "trs80/settings_schema.c" "trs80/network.c" "trs80/debugger.c" "trs80/program.c" "trs80/web.c" "trs80/keyboard.c" "trs80/cjson/cJSON.c"
    INCLUDE_DIRS "../../../shared" "." "trs80/cjson"
    EMBED_FILES "../../../shared/backlight.html" "../../bitstreams/trs80.bin" "${CMAKE_CURRENT_BINARY_DIR}/model1-level2.bin" "trs80/index.html"
    PRIV_REQUIRES esp_driver_ledc esp_driver_gpio esp_driver_spi esp_driver_uart spiffs esp_timer esp_wifi esp_http_server esp_netif esp_event nvs_flash
)
# Create an empty tape filesystem image as a separate flash target. Normal
# firmware flashing must not erase saved programs; provision with tapes-flash.
spiffs_create_partition_image(tapes "${CMAKE_CURRENT_LIST_DIR}/../../tapes")
