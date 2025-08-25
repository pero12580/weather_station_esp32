idf_component_register(SRCS "weather_staion_esp32.c"
                       INCLUDE_DIRS "."
                       REQUIRES driver freertos esp_wifi esp_netif esp_event nvs_flash esp_http_server)