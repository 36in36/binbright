idf_component_register(
    SRCS "main.c" "ui.c" "binbright_net.c" "binbright_wifi.c" "logo_img.c"
    INCLUDE_DIRS "."
    REQUIRES esp_timer esp_driver_uart esp_app_format esp_wifi esp_netif esp_event nvs_flash
)
