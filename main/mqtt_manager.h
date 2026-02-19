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
 *
 * @param[in] topic     Mesajin geldigi topic (null-terminated degil).
 * @param[in] topic_len Topic uzunlugu.
 * @param[in] data      Gelen mesaj verisi (null-terminated degil).
 * @param[in] data_len  Mesaj verisi uzunlugu.
 */
typedef void (*mqtt_data_cb_t)(const char *topic, int topic_len,
                               const char *data, int data_len);

/**
 * @brief MQTT istemcisini baslatir ve broker'a baglanir.
 *
 * Verilen broker URI'sine gore MQTT istemcisini olusturur,
 * event handler'i kaydeder ve baglanti kurar.
 * Baglanti kurulana kadar bloklayici olarak bekler.
 *
 * @param[in] broker_uri MQTT broker adresi (ornek: "mqtt://192.168.1.4:1883").
 *
 * @return
 *      - ESP_OK:   Broker'a basariyla baglandi.
 *      - ESP_FAIL: Baglanti zaman asimina ugradi veya kurulamadi.
 */
esp_err_t mqtt_manager_init(const char *broker_uri);

/**
 * @brief Belirtilen topic'e bir MQTT mesaji yayinlar (publish).
 *
 * QoS 1 seviyesinde mesaj gonderir (en az bir kez teslim garantisi).
 *
 * @param[in] topic Mesajin yayinlanacagi MQTT topic'i.
 * @param[in] data  Gonderilecek mesaj icerigi (null-terminated string).
 *
 * @return
 *      - ESP_OK:   Mesaj basariyla kuyruga alindi.
 *      - ESP_FAIL: Mesaj gonderilemedi.
 */
esp_err_t mqtt_manager_publish(const char *topic, const char *data);

/**
 * @brief Belirtilen topic'e binary veri yayinlar (publish).
 *
 * QoS 1 seviyesinde mesaj gonderir. String olmayan (binary)
 * veriler icin kullanilir (ornegin OTA status mesajlari).
 *
 * @param[in] topic Mesajin yayinlanacagi MQTT topic'i.
 * @param[in] data  Gonderilecek veri.
 * @param[in] len   Veri uzunlugu (byte).
 *
 * @return
 *      - ESP_OK:   Mesaj basariyla kuyruga alindi.
 *      - ESP_FAIL: Mesaj gonderilemedi.
 */
esp_err_t mqtt_manager_publish_bin(const char *topic, const void *data, int len);

/**
 * @brief Belirtilen topic'e abone olur (subscribe).
 *
 * QoS 1 seviyesinde subscribe yapar.
 *
 * @param[in] topic Abone olunacak MQTT topic'i.
 *
 * @return
 *      - ESP_OK:   Subscribe basariyla kuyruga alindi.
 *      - ESP_FAIL: Subscribe gonderilemedi.
 */
esp_err_t mqtt_manager_subscribe(const char *topic);

/**
 * @brief Gelen MQTT mesajlari icin callback fonksiyonu kaydeder.
 *
 * Kaydedilen callback, MQTT_EVENT_DATA olayi her tetiklendiginde
 * topic ve data bilgileriyle birlikte cagrilir.
 *
 * @param[in] callback Kaydedilecek callback fonksiyonu (NULL ile iptal).
 */
void mqtt_manager_set_data_callback(mqtt_data_cb_t callback);

#endif /* MQTT_MANAGER_H */
