/**
 * @file ota_manager.c
 * @brief MQTT chunk-bazli OTA guncelleme modulu implementasyonu.
 *
 * Python OTA istemcisinden MQTT uzerinden gelen firmware chunk'larini
 * CRC32 ile dogrulayarak OTA partition'a yazar. Tum chunk'lar
 * alindiktan sonra SHA-256 ile butunluk kontrolu yapar.
 *
 * Protokol:
 *   info JSON -> "ready" -> chunk (CRC32+data) -> "ack:N" -> ... -> "verify" -> "success" -> "reboot"
 */

#include "ota_manager.h"

#include <string.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_rom_crc.h"
#include "cJSON.h"
#include "mbedtls/sha256.h"
#include "mbedtls/md.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "OTA_MANAGER";

/** @brief CRC32 header boyutu (her chunk payload'inin basinda). */
#define CRC32_HEADER_SIZE 4

/** @brief OTA oturum bilgilerini tutan dahili yapi. */
typedef struct {
    ota_state_t          state;
    ota_status_cb_t      status_cb;

    /* Firmware meta bilgileri (info JSON'dan parse edilir) */
    int                  file_size;
    int                  total_chunks;
    int                  chunk_size;
    char                 expected_sha256[65];
    char                 expected_signature[65];

    /* OTA flash islem handle'lari */
    const esp_partition_t *update_partition;
    esp_ota_handle_t     ota_handle;

    /* Chunk takip */
    int                  next_expected_chunk;
    int                  bytes_written;

    /* SHA-256 incremental hesaplama */
    mbedtls_sha256_context sha256_ctx;
} ota_session_t;

static ota_session_t s_ota;

/* ── Yardimci fonksiyonlar ─────────────────────────────────── */

static void send_status(const char *fmt, ...)
{
    if (s_ota.status_cb == NULL) return;

    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    s_ota.status_cb(buf);
}

static void ota_abort_session(const char *reason)
{
    ESP_LOGE(TAG, "OTA iptal: %s", reason);

    if (s_ota.state == OTA_STATE_RECEIVING || s_ota.state == OTA_STATE_PREPARING) {
        esp_ota_abort(s_ota.ota_handle);
    }

    mbedtls_sha256_free(&s_ota.sha256_ctx);

    s_ota.state = OTA_STATE_IDLE;
    send_status("error:%s", reason);
}

/* ── Public API ────────────────────────────────────────────── */

esp_err_t ota_manager_init(ota_status_cb_t status_cb)
{
    if (status_cb == NULL) {
        ESP_LOGE(TAG, "status_cb NULL olamaz!");
        return ESP_FAIL;
    }

    memset(&s_ota, 0, sizeof(s_ota));
    s_ota.state = OTA_STATE_IDLE;
    s_ota.status_cb = status_cb;

    ESP_LOGI(TAG, "OTA manager baslatildi.");
    return ESP_OK;
}

void ota_manager_mark_valid(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;

    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
        if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(TAG, "OTA sonrasi ilk boot, firmware gecerli olarak isaretleniyor...");
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }

    ESP_LOGI(TAG, "Aktif partition: %s (addr=0x%lx, size=0x%lx)",
             running->label, running->address, running->size);
}

ota_state_t ota_manager_get_state(void)
{
    return s_ota.state;
}

/* ── Info Handler ──────────────────────────────────────────── */

void ota_handle_info(const char *data, int data_len)
{
    if (s_ota.state != OTA_STATE_IDLE) {
        ESP_LOGW(TAG, "OTA zaten devam ediyor, info reddedildi (state=%d).", s_ota.state);
        send_status("error:busy");
        return;
    }

    s_ota.state = OTA_STATE_PREPARING;

    /* JSON parse */
    char *json_str = malloc(data_len + 1);
    if (json_str == NULL) {
        ota_abort_session("malloc_fail");
        return;
    }
    memcpy(json_str, data, data_len);
    json_str[data_len] = '\0';

    cJSON *root = cJSON_Parse(json_str);
    free(json_str);

    if (root == NULL) {
        ota_abort_session("json_parse_fail");
        return;
    }

    cJSON *j_size   = cJSON_GetObjectItem(root, "file_size");
    cJSON *j_chunks = cJSON_GetObjectItem(root, "total_chunks");
    cJSON *j_csz    = cJSON_GetObjectItem(root, "chunk_size");
    cJSON *j_sha    = cJSON_GetObjectItem(root, "sha256");

    if (!cJSON_IsNumber(j_size) || !cJSON_IsNumber(j_chunks) || !cJSON_IsNumber(j_csz)) {
        cJSON_Delete(root);
        ota_abort_session("json_missing_fields");
        return;
    }

    s_ota.file_size    = j_size->valueint;
    s_ota.total_chunks = j_chunks->valueint;
    s_ota.chunk_size   = j_csz->valueint;

    /* SHA-256 opsiyonel (geriye donuk uyumluluk icin) */
    if (cJSON_IsString(j_sha) && strlen(j_sha->valuestring) == 64) {
        strncpy(s_ota.expected_sha256, j_sha->valuestring, 64);
        s_ota.expected_sha256[64] = '\0';
    } else {
        s_ota.expected_sha256[0] = '\0';
        ESP_LOGW(TAG, "SHA-256 bilgisi yok, butunluk kontrolu atlanacak.");
    }

    /* HMAC-SHA256 imza (opsiyonel) */
    cJSON *j_sig = cJSON_GetObjectItem(root, "signature");
    if (cJSON_IsString(j_sig) && strlen(j_sig->valuestring) == 64) {
        strncpy(s_ota.expected_signature, j_sig->valuestring, 64);
        s_ota.expected_signature[64] = '\0';
        ESP_LOGI(TAG, "Firmware imzasi alindi: %.16s...", s_ota.expected_signature);
    } else {
        s_ota.expected_signature[0] = '\0';
    }

    cJSON_Delete(root);

    /* Signing key tanimliysa imzasiz firmware'i hemen reddet */
    if (s_ota.expected_signature[0] == '\0' && CONFIG_OTA_SIGNING_KEY[0] != '\0') {
        ESP_LOGE(TAG, "Firmware imzasiz! Signing key tanimli, OTA reddedildi.");
        s_ota.state = OTA_STATE_IDLE;
        send_status("error:unsigned_firmware");
        return;
    }

    ESP_LOGI(TAG, "Firmware bilgisi: size=%d, chunks=%d, chunk_size=%d",
             s_ota.file_size, s_ota.total_chunks, s_ota.chunk_size);

    if (s_ota.expected_sha256[0] != '\0') {
        ESP_LOGI(TAG, "Beklenen SHA-256: %.16s...", s_ota.expected_sha256);
    }

    /* OTA partition bul */
    s_ota.update_partition = esp_ota_get_next_update_partition(NULL);
    if (s_ota.update_partition == NULL) {
        ota_abort_session("no_ota_partition");
        return;
    }

    ESP_LOGI(TAG, "Hedef partition: %s (addr=0x%lx, size=0x%lx)",
             s_ota.update_partition->label,
             s_ota.update_partition->address,
             s_ota.update_partition->size);

    if (s_ota.file_size > (int)s_ota.update_partition->size) {
        ota_abort_session("firmware_too_large");
        return;
    }

    /* OTA begin */
    esp_err_t err = esp_ota_begin(s_ota.update_partition,
                                  OTA_WITH_SEQUENTIAL_WRITES,
                                  &s_ota.ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin hatasi: %s", esp_err_to_name(err));
        s_ota.state = OTA_STATE_IDLE;
        send_status("error:ota_begin_fail");
        return;
    }

    /* SHA-256 context baslatma */
    mbedtls_sha256_init(&s_ota.sha256_ctx);
    mbedtls_sha256_starts(&s_ota.sha256_ctx, 0);

    s_ota.next_expected_chunk = 0;
    s_ota.bytes_written = 0;
    s_ota.state = OTA_STATE_RECEIVING;

    ESP_LOGI(TAG, "OTA hazir, chunk bekleniyor...");
    send_status("ready");
}

/* ── Chunk Handler ─────────────────────────────────────────── */

void ota_handle_chunk(int chunk_index, const uint8_t *data, int data_len)
{
    if (s_ota.state != OTA_STATE_RECEIVING) {
        ESP_LOGW(TAG, "Chunk reddedildi, state=%d", s_ota.state);
        return;
    }

    /* Minimum boyut kontrolu: 4 byte CRC + en az 1 byte data */
    if (data_len <= CRC32_HEADER_SIZE) {
        ESP_LOGE(TAG, "Chunk %d: payload cok kisa (%d byte)", chunk_index, data_len);
        send_status("nack:%d", chunk_index);
        return;
    }

    /* Duplicate chunk kontrolu (QoS 1 tekrarlayabilir) */
    if (chunk_index < s_ota.next_expected_chunk) {
        ESP_LOGW(TAG, "Chunk %d: zaten alindi, ACK tekrarlaniyor.", chunk_index);
        send_status("ack:%d", chunk_index);
        return;
    }

    /* Sequence kontrolu */
    if (chunk_index != s_ota.next_expected_chunk) {
        ESP_LOGE(TAG, "Chunk sirasi hatasi! Beklenen=%d, gelen=%d",
                 s_ota.next_expected_chunk, chunk_index);
        send_status("nack:%d", chunk_index);
        return;
    }

    /* CRC32 dogrulama */
    uint32_t received_crc;
    memcpy(&received_crc, data, CRC32_HEADER_SIZE);

    const uint8_t *fw_data = data + CRC32_HEADER_SIZE;
    int fw_data_len = data_len - CRC32_HEADER_SIZE;

    uint32_t computed_crc = esp_rom_crc32_le(0, fw_data, fw_data_len);

    if (received_crc != computed_crc) {
        ESP_LOGE(TAG, "Chunk %d: CRC32 uyumsuz! rx=0x%08lx, calc=0x%08lx",
                 chunk_index, (unsigned long)received_crc, (unsigned long)computed_crc);
        send_status("nack:%d", chunk_index);
        return;
    }

    /* Flash'a yaz */
    esp_err_t err = esp_ota_write(s_ota.ota_handle, fw_data, fw_data_len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_write hatasi: %s", esp_err_to_name(err));
        ota_abort_session("flash_write_fail");
        return;
    }

    /* SHA-256 guncelle */
    mbedtls_sha256_update(&s_ota.sha256_ctx, fw_data, fw_data_len);

    s_ota.bytes_written += fw_data_len;
    s_ota.next_expected_chunk++;

    /* Her %10'da bir ilerleme logla */
    if (s_ota.file_size > 0) {
        int progress = (int)((int64_t)s_ota.bytes_written * 100 / s_ota.file_size);
        int prev_progress = (int)((int64_t)(s_ota.bytes_written - fw_data_len) * 100 / s_ota.file_size);
        if (progress / 10 != prev_progress / 10) {
            ESP_LOGI(TAG, "Ilerleme: %d%% (%d/%d byte, chunk %d/%d)",
                     progress, s_ota.bytes_written, s_ota.file_size,
                     s_ota.next_expected_chunk, s_ota.total_chunks);
        }
    }

    send_status("ack:%d", chunk_index);
}

/* ── Command Handler ───────────────────────────────────────── */

void ota_handle_command(const char *cmd, int cmd_len)
{
    /* Null-terminate icin kopyala */
    char cmd_buf[32];
    int len = cmd_len < (int)(sizeof(cmd_buf) - 1) ? cmd_len : (int)(sizeof(cmd_buf) - 1);
    memcpy(cmd_buf, cmd, len);
    cmd_buf[len] = '\0';

    ESP_LOGI(TAG, "Komut alindi: %s", cmd_buf);

    /* ── VERIFY ── */
    if (strcmp(cmd_buf, "verify") == 0) {
        if (s_ota.state != OTA_STATE_RECEIVING) {
            ESP_LOGW(TAG, "Verify reddedildi, state=%d", s_ota.state);
            send_status("error:invalid_state");
            return;
        }

        if (s_ota.next_expected_chunk < s_ota.total_chunks) {
            ESP_LOGE(TAG, "Eksik chunk! Alınan=%d, beklenen=%d",
                     s_ota.next_expected_chunk, s_ota.total_chunks);
            ota_abort_session("incomplete_transfer");
            return;
        }

        s_ota.state = OTA_STATE_VERIFYING;
        ESP_LOGI(TAG, "Dogrulama basliyor... (%d byte yazildi)", s_ota.bytes_written);

        /* esp_ota_end: image header dogrulamasi */
        esp_err_t err = esp_ota_end(s_ota.ota_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_end hatasi: %s", esp_err_to_name(err));
            mbedtls_sha256_free(&s_ota.sha256_ctx);
            s_ota.state = OTA_STATE_IDLE;
            send_status("error:image_invalid");
            return;
        }

        /* SHA-256 butunluk kontrolu */
        if (s_ota.expected_sha256[0] != '\0') {
            uint8_t hash[32];
            mbedtls_sha256_finish(&s_ota.sha256_ctx, hash);
            mbedtls_sha256_free(&s_ota.sha256_ctx);

            char computed_hex[65];
            for (int i = 0; i < 32; i++) {
                sprintf(computed_hex + (i * 2), "%02x", hash[i]);
            }
            computed_hex[64] = '\0';

            ESP_LOGI(TAG, "SHA-256 hesaplanan: %.16s...", computed_hex);
            ESP_LOGI(TAG, "SHA-256 beklenen:   %.16s...", s_ota.expected_sha256);

            if (strcmp(computed_hex, s_ota.expected_sha256) != 0) {
                ESP_LOGE(TAG, "SHA-256 UYUMSUZ!");
                s_ota.state = OTA_STATE_IDLE;
                send_status("error:hash_mismatch");
                return;
            }

            ESP_LOGI(TAG, "SHA-256 dogrulama basarili.");

            /* HMAC-SHA256 imza dogrulama */
            if (s_ota.expected_signature[0] != '\0') {
                const char *key = CONFIG_OTA_SIGNING_KEY;
                if (key[0] == '\0') {
                    ESP_LOGW(TAG, "Signing key bos, imza dogrulanamaz!");
                    s_ota.state = OTA_STATE_IDLE;
                    send_status("error:no_signing_key");
                    return;
                }

                uint8_t hmac_out[32];
                mbedtls_md_hmac(
                    mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                    (const uint8_t *)key, strlen(key),
                    (const uint8_t *)computed_hex, 64,
                    hmac_out
                );

                char hmac_hex[65];
                for (int i = 0; i < 32; i++) {
                    sprintf(hmac_hex + (i * 2), "%02x", hmac_out[i]);
                }
                hmac_hex[64] = '\0';

                ESP_LOGI(TAG, "HMAC hesaplanan: %.16s...", hmac_hex);
                ESP_LOGI(TAG, "HMAC beklenen:   %.16s...", s_ota.expected_signature);

                if (strcmp(hmac_hex, s_ota.expected_signature) != 0) {
                    ESP_LOGE(TAG, "HMAC-SHA256 imza UYUMSUZ! Sahte firmware olabilir.");
                    s_ota.state = OTA_STATE_IDLE;
                    send_status("error:signature_mismatch");
                    return;
                }

                ESP_LOGI(TAG, "HMAC-SHA256 imza dogrulama basarili.");
            }

        } else {
            mbedtls_sha256_free(&s_ota.sha256_ctx);
            ESP_LOGW(TAG, "SHA-256 beklenen hash yok, atlanıyor.");
        }

        s_ota.state = OTA_STATE_COMPLETE;
        ESP_LOGI(TAG, "OTA dogrulama basarili! Reboot bekleniyor...");
        send_status("success");
        return;
    }

    /* ── REBOOT ── */
    if (strcmp(cmd_buf, "reboot") == 0) {
        if (s_ota.state != OTA_STATE_COMPLETE) {
            ESP_LOGW(TAG, "Reboot reddedildi, state=%d", s_ota.state);
            send_status("error:not_verified");
            return;
        }

        esp_err_t err = esp_ota_set_boot_partition(s_ota.update_partition);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Boot partition ayarlanamadi: %s", esp_err_to_name(err));
            s_ota.state = OTA_STATE_IDLE;
            send_status("error:set_boot_fail");
            return;
        }

        ESP_LOGI(TAG, "OTA basarili! Cihaz yeniden baslatiliyor...");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_restart();
        return;
    }

    /* ── ABORT ── */
    if (strcmp(cmd_buf, "abort") == 0) {
        if (s_ota.state == OTA_STATE_IDLE) {
            ESP_LOGW(TAG, "OTA zaten IDLE durumunda.");
            return;
        }
        ota_abort_session("user_abort");
        return;
    }

    ESP_LOGW(TAG, "Bilinmeyen komut: %s", cmd_buf);
}
