idf_component_register(
    SRCS "app_runner.c"
    INCLUDE_DIRS "."
    REQUIRES core mqtt_manager ota crypto_utils
)
