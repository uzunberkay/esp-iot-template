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
    OTA_STATE_IDLE,         /**< Bos, guncelleme bekleniyor. */
    OTA_STATE_PREPARING,    /**< Info alindi, partition hazirlaniyor. */
    OTA_STATE_RECEIVING,    /**< Chunk'lar aliniyor. */
    OTA_STATE_VERIFYING,    /**< Tum chunk'lar alindi, dogrulama yapiliyor. */
    OTA_STATE_COMPLETE,     /**< Dogrulama basarili, reboot bekleniyor. */
    OTA_STATE_ERROR,        /**< Hata durumu. */
} ota_state_t;

/**
 * @brief OTA durum mesajlarini MQTT'ye iletmek icin callback tipi.
 *
 * @param[in] status_msg Gonderilecek durum mesaji (null-terminated).
 */
typedef void (*ota_status_cb_t)(const char *status_msg);

/**
 * @brief OTA manager modulunu baslatir.
 *
 * Dahili state'i IDLE'a sifirlar. app_main() basinda bir kez cagrilmalidir.
 *
 * @param[in] status_cb Durum mesajlarini MQTT status topic'ine ileten callback.
 *                      NULL olamaz.
 *
 * @return
 *      - ESP_OK:   Baslatma basarili.
 *      - ESP_FAIL: Gecersiz parametre.
 */
esp_err_t ota_manager_init(ota_status_cb_t status_cb);

/**
 * @brief Firmware bilgisi JSON mesajini isler.
 *
 * JSON'dan file_size, sha256, total_chunks, chunk_size cikarir.
 * Hedef OTA partition'i bulur, esp_ota_begin() cagirir ve
 * "ready" status mesaji gonderir.
 *
 * @param[in] data     JSON verisi (null-terminated degil).
 * @param[in] data_len JSON verisi uzunlugu.
 */
void ota_handle_info(const char *data, int data_len);

/**
 * @brief Firmware chunk verisini isler.
 *
 * Chunk payload formati: [CRC32_LE (4 byte)][firmware_data (N byte)]
 *
 * Islem siralari:
 * 1. State kontrolu (RECEIVING olmali)
 * 2. Sequence kontrolu (beklenen index ile eslesmeli)
 * 3. CRC32 dogrulamasi
 * 4. esp_ota_write() ile flash'a yazma
 * 5. SHA-256 incremental guncelleme
 * 6. "ack:{index}" mesaji gonderme
 *
 * @param[in] chunk_index Chunk sira numarasi (0-based).
 * @param[in] data        CRC32 + firmware binary verisi.
 * @param[in] data_len    Toplam payload uzunlugu (CRC32 dahil).
 */
void ota_handle_chunk(int chunk_index, const uint8_t *data, int data_len);

/**
 * @brief OTA komutlarini isler (verify, reboot, abort).
 *
 * - "verify": esp_ota_end() + SHA-256 dogrulama -> "success" veya "error:..."
 * - "reboot": esp_ota_set_boot_partition() + esp_restart()
 * - "abort":  OTA iptal, state IDLE'a doner
 *
 * @param[in] cmd     Komut string'i (null-terminated degil).
 * @param[in] cmd_len Komut uzunlugu.
 */
void ota_handle_command(const char *cmd, int cmd_len);

/**
 * @brief Mevcut firmware'i gecerli olarak isaretler (rollback korumasi).
 *
 * OTA sonrasi ilk boot'ta, temel islevler (WiFi + MQTT) dogrulandiktan
 * sonra cagrilmalidir. Cagrilmazsa bir sonraki reboot'ta eski firmware'e
 * otomatik geri donulur.
 */
void ota_manager_mark_valid(void);

/**
 * @brief Mevcut OTA state'ini dondurur.
 *
 * @return Guncel OTA durumu.
 */
ota_state_t ota_manager_get_state(void);

#endif /* OTA_MANAGER_H */
