/**
 * @file mqtt_manager.h
 * @brief MQTT istemci yonetim modulu public API tanimlari.
 *
 * ESP-IDF esp_mqtt kutuphanesi uzerinden bir MQTT broker'a
 * baglanmayi, mesaj yayinlamayi (publish) ve baglanti durumunun
 * takibini saglayan fonksiyonlari sunar.
 *
 * @note Kullanmadan once WiFi baglantisinin kurulmus olmasi gerekir.
 */

#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include "esp_err.h"

/**
 * @brief MQTT verisi alındiginda cagrilacak callback tipi.
 */
typedef void (*mqtt_data_cb_t)(const char *topic, int topic_len,
                               const char *data, int data_len);

esp_err_t mqtt_manager_init(const char *broker_uri);
esp_err_t mqtt_manager_publish(const char *topic, const char *data);
esp_err_t mqtt_manager_publish_bin(const char *topic, const void *data, int len);
esp_err_t mqtt_manager_subscribe(const char *topic);
void mqtt_manager_set_data_callback(mqtt_data_cb_t callback);

#endif /* MQTT_MANAGER_H */
