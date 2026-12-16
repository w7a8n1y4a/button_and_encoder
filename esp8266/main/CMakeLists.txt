idf_component_register(
    SRCS "app_main.c" "button_encoder_shared.c" "button_encoder_gpio_shared.c" "pu8266_config.c" "pu8266_http.c" "pu8266_log.c"
         "pu_base64.c" "pu_documents.c"
    INCLUDE_DIRS "." "../../common"
    EMBED_TXTFILES tls_roots.pem
    REQUIRES esp8266 esp_common freertos nvs_flash app_update spi_flash lwip json mqtt esp_http_client esp-tls)
