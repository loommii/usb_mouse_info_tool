idf_component_register(SRCS "usb_mouse_info_tool.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_wifi esp_http_server nvs_flash usb_host_hid
                       )
