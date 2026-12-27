idf_component_register(SRCS "panel.c" "dashboard.c" "menu.c" INCLUDE_DIRS "." REQUIRES vedirect touch PRIV_REQUIRES freertos esp_driver_spi esp_driver_gpio esp_driver_ledc esp_timer esp_pm)
