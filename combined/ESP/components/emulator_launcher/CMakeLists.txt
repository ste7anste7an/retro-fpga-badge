idf_component_register(SRCS "emulator_launcher.c" INCLUDE_DIRS "."
 EMBED_FILES "launcher.html"
 REQUIRES esp_http_server badge_common gamepad
 PRIV_REQUIRES nvs_flash esp_system)
