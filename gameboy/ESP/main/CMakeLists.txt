if(NOT DEFINED GB_FPGA_IMAGE)
 set(GB_FPGA_IMAGE "${CMAKE_CURRENT_LIST_DIR}/../../bitstreams/gameboy.bin")
endif()
idf_component_register(SRCS "../../../shared/lcd_backlight.c" "../../../shared/backlight_policy.c" "main.c" "machine.c" "frame.c" "display.c" "lcd_render.c" "web.c" "settings.c" "settings_schema.c" "network.c" "bitstream.c" "logger.c" "cjson/cJSON.c"
 INCLUDE_DIRS "../../../shared" "." "cjson" EMBED_FILES "../../../shared/backlight.html" "${GB_FPGA_IMAGE}" "../../roms/demo.gb" "index.html"
 PRIV_REQUIRES esp_driver_ledc esp_driver_gpio esp_driver_spi esp_timer spiffs esp_wifi esp_http_server esp_netif esp_event nvs_flash lwip)
spiffs_create_partition_image(tapes "${CMAKE_CURRENT_LIST_DIR}/../../storage")
