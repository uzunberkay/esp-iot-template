idf_component_register(SRCS "crypto_utils.c" "ota_manager.c" "main.c" "wifi_manager.c" "system_info.c" "mqtt_manager.c"
                    INCLUDE_DIRS "."
                    REQUIRES json mbedtls app_update mqtt esp_rom
                             esp_wifi nvs_flash esp_event esp_netif
                             spi_flash esp_http_client esp-tls
                    EMBED_TXTFILES ${PROJECT_DIR}/certs/ca.crt)
