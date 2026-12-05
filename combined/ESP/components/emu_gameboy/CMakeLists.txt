get_filename_component(WORKSPACE "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(GB "${WORKSPACE}/gameboy/ESP/main")
configure_file("${GB}/index.html" "${CMAKE_CURRENT_BINARY_DIR}/gameboy.html" COPYONLY)
idf_component_register(SRCS "start.c" "${GB}/machine.c" "${GB}/web.c" "${GB}/settings.c"
 "${GB}/frame.c" "${GB}/display.c" "${GB}/lcd_render.c" "${GB}/settings_schema.c" "${GB}/network.c"
 INCLUDE_DIRS "${GB}"
 EMBED_FILES "${WORKSPACE}/gameboy/bitstreams/gameboy.bin" "${WORKSPACE}/gameboy/roms/demo.gb" "${CMAKE_CURRENT_BINARY_DIR}/gameboy.html"
 REQUIRES badge_common emulator_launcher gamepad
 PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_timer spiffs esp_wifi esp_http_server esp_netif esp_event nvs_flash lwip)
# The two projects use common API names. Namespace only Game Boy exports,
# including references inside its original headers; keep separate static state.
foreach(symbol machine_init machine_read machine_write machine_set machine_get
 settings settings_init settings_valid settings_save settings_decode network_start network_status web_start)
 target_compile_definitions(${COMPONENT_LIB} PRIVATE "${symbol}=gb_${symbol}")
endforeach()
target_compile_definitions(${COMPONENT_LIB} PRIVATE EMULATOR_LAUNCHER=1)
