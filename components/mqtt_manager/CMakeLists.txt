idf_component_register(
    SRCS "mqtt_manager.c"
    INCLUDE_DIRS "."
    REQUIRES mqtt esp-tls esp_http_client
    EMBED_TXTFILES "${CMAKE_SOURCE_DIR}/certs/ca.crt"
)
