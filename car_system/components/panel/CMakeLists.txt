idf_component_register(SRCS "panel.c" "dashboard.c" INCLUDE_DIRS "." REQUIRES vedirect PRIV_REQUIRES freertos esp_driver_spi esp_driver_gpio esp_timer)
