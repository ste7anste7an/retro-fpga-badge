get_filename_component(WORKSPACE "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(TRS "${WORKSPACE}/starter/ESP/main")
configure_file("${TRS}/trs80/index.html" "${CMAKE_CURRENT_BINARY_DIR}/trs80.html" COPYONLY)
configure_file("${WORKSPACE}/starter/bitstreams/trs80-volume.bin" "${CMAKE_CURRENT_BINARY_DIR}/trs80.bin" COPYONLY)
configure_file("${WORKSPACE}/starter/roms/setup-monitor.bin" "${CMAKE_CURRENT_BINARY_DIR}/model1-level2.bin" COPYONLY)
idf_component_register(SRCS "start.c" "${TRS}/trs80/machine.c" "${TRS}/trs80/codec.c"
 "${TRS}/trs80/display.c" "${TRS}/trs80/tape.c" "${TRS}/trs80/console.c" "${TRS}/trs80/settings.c"
 "${TRS}/trs80/settings_schema.c" "${TRS}/trs80/network.c" "${TRS}/trs80/debugger.c"
 "${TRS}/trs80/program.c" "${TRS}/trs80/web.c" "${TRS}/trs80/keyboard.c"
 INCLUDE_DIRS "${TRS}" "${TRS}/trs80"
 EMBED_FILES "${CMAKE_CURRENT_BINARY_DIR}/trs80.bin" "${CMAKE_CURRENT_BINARY_DIR}/model1-level2.bin" "${CMAKE_CURRENT_BINARY_DIR}/trs80.html"
 REQUIRES badge_common emulator_launcher gamepad
 PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_uart spiffs esp_timer esp_wifi esp_http_server esp_netif esp_event nvs_flash)
target_compile_definitions(${COMPONENT_LIB} PRIVATE EMULATOR_LAUNCHER=1)
