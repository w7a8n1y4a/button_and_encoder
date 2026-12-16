idf_component_register(
    SRCS "app_main.c" "provision.c" "../common/button_encoder.c"
         "../common/button_encoder_gpio.c"
    INCLUDE_DIRS "." "../common"
    REQUIRES pepeunit_esp_idf_client esp_driver_gpio esp_timer esp_common freertos
             app_update esp_partition nvs_flash
)
