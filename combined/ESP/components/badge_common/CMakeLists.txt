get_filename_component(WORKSPACE "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(COMMON "${WORKSPACE}/gameboy/ESP/main")
idf_component_register(SRCS "${COMMON}/bitstream.c" "${COMMON}/logger.c" "${COMMON}/cjson/cJSON.c" "${WORKSPACE}/shared/lcd_backlight.c" "${WORKSPACE}/shared/backlight_policy.c"
 INCLUDE_DIRS "${COMMON}" "${COMMON}/cjson" "${WORKSPACE}/shared"
 EMBED_FILES "${WORKSPACE}/shared/backlight.html"
 REQUIRES esp_driver_gpio esp_driver_spi esp_http_server
 PRIV_REQUIRES esp_timer esp_driver_ledc nvs_flash)
