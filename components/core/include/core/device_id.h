/**
 * @file device_id.h
 * @brief Cihaz kimligi ve MQTT topic prefix API.
 *
 * STA MAC adresinden "ESP32:XXXXXXXXXXXX" base topic ve
 * "ESP32:XXX/ota/" prefix uretimi. Donanima sadece MAC okuma ile dokunur.
 */

#ifndef CORE_DEVICE_ID_H
#define CORE_DEVICE_ID_H

#include <stddef.h>

/** @brief Cihaz base topic buffer onerilen boyut (orn: "ESP32:94B5552B3E34"). */
#define DEVICE_ID_BASE_MAX 32

/** @brief OTA prefix buffer onerilen boyut (orn: "ESP32:94B5552B3E34/ota/"). */
#define DEVICE_ID_OTA_PREFIX_MAX 64

/** @brief OTA status topic onerilen boyut. */
#define DEVICE_ID_OTA_STATUS_TOPIC_MAX 64

/**
 * @brief Cihaz base topic'ini doldurur (orn: "ESP32:94B5552B3E34").
 *
 * esp_read_mac(ESP_MAC_WIFI_STA) ile MAC okunur ve buf'a yazilir.
 *
 * @param[out] buf   Cikti buffer'i (en az DEVICE_ID_BASE_MAX).
 * @param[in]  size  Buffer boyutu.
 * @return Yazilan karakter sayisi (null dahil); hata durumunda 0.
 */
int device_id_get_base(char *buf, size_t size);

/**
 * @brief OTA topic prefix'ini doldurur (orn: "ESP32:94B5552B3E34/ota/").
 *
 * @param[out] buf   Cikti buffer'i (en az DEVICE_ID_OTA_PREFIX_MAX).
 * @param[in]  size  Buffer boyutu.
 * @return Yazilan karakter sayisi (null dahil); prefix uzunligi = return - 1.
 */
int device_id_get_ota_prefix(char *buf, size_t size);

/**
 * @brief OTA status publish topic'ini doldurur (orn: "ESP32:94B5552B3E34/ota/status").
 *
 * @param[out] buf   Cikti buffer'i (en az DEVICE_ID_OTA_STATUS_TOPIC_MAX).
 * @param[in]  size  Buffer boyutu.
 * @return Yazilan karakter sayisi (null dahil).
 */
int device_id_get_ota_status_topic(char *buf, size_t size);

#endif /* CORE_DEVICE_ID_H */
