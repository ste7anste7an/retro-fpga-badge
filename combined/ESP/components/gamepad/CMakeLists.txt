idf_component_register(SRCS "pad_map.c" "pad_hid.c" "pad_peer.c" "gamepad.c" INCLUDE_DIRS "."
 EMBED_FILES "gamepad.html" REQUIRES esp_http_server badge_common
 PRIV_REQUIRES bt esp_hid nvs_flash esp_timer)
