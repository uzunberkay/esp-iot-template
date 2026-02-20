/**
 * @file ota_manager.h
 * @brief MQTT chunk-bazli OTA guncelleme modulu API'si.
 *
 * Python OTA istemcisi ile uyumlu, paket bazli handshake protokolune
 * sahip profesyonel OTA sistemi. Per-chunk CRC32 dogrulamasi,
 * SHA-256 butunluk kontrolu ve otomatik rollback destekler.
 *
 * Protokol akisi:
 *   info (JSON) -> ready -> chunk+ACK -> verify -> success -> reboot
 *
 * @note WiFi ve MQTT baglantisinin aktif olmasi gerekir.
 */

#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

/** @brief OTA state machine durumlari. */
typedef enum {
    OTA_STATE_IDLE,
    OTA_STATE_PREPARING,
    OTA_STATE_RECEIVING,
    OTA_STATE_VERIFYING,
    OTA_STATE_COMPLETE,
    OTA_STATE_ERROR,
} ota_state_t;

/**
 * @brief OTA durum mesajlarini MQTT'ye iletmek icin callback tipi.
 */
typedef void (*ota_status_cb_t)(const char *status_msg);

esp_err_t ota_manager_init(ota_status_cb_t status_cb);
void ota_handle_info(const char *data, int data_len);
void ota_handle_chunk(int chunk_index, const uint8_t *data, int data_len);
void ota_handle_command(const char *cmd, int cmd_len);
void ota_manager_mark_valid(void);
ota_state_t ota_manager_get_state(void);

#endif /* OTA_MANAGER_H */
