set(cjson_dir "$ENV{IDF_PATH}/../managed_components/espressif__cjson")
if(NOT EXISTS "${cjson_dir}")
    set(cjson_dir "${CMAKE_CURRENT_SOURCE_DIR}/../managed_components/espressif__cjson")
endif()

idf_component_register(SRCS
                       "app_main.c"
                       "nvs_storage.c"
                       "auth_manager.c"
                       "http_server.c"
                       "http_handlers.c"
                       "wifi_config.c"
                       "ws2812_led.c"
                       "reset_button.c"
                       "utils/json_converters.c"
                       INCLUDE_DIRS "." "${cjson_dir}/cJSON" "include" "utils"
                       REQUIRES esp_wifi esp_http_server nvs_flash esp_timer usb_host_hid freertos
                       PRIV_REQUIRES cjson esp_driver_gpio led_strip driver
                       )
