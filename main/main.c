/**
 * @file main.c
 * @brief Uygulamanin giris noktasi (entry point).
 *
 * WiFi baglantisi, MQTT mesaj gonderimi, OTA guncelleme yonetimi
 * ve sistem bilgisi loglama islemlerini ilgili modullere devreder.
 *
 * OTA topic yapisi:
 *   ESP32:{MAC}/ota/info     <- firmware bilgisi (JSON)
 *   ESP32:{MAC}/ota/chunk/+  <- firmware chunk'lari (binary)
 *   ESP32:{MAC}/ota/command  <- komutlar (verify, reboot, abort)
 *   ESP32:{MAC}/ota/status   -> durum mesajlari (ready, ack:N, success, error)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"
#include "wifi_manager.h"
#include "mqtt_manager.h"
#include "ota_manager.h"
#include "crypto_utils.h"
#include "system_info.h"

static const char *TAG = "APP_MAIN";
static const char *NET_TAG = "NETWORK_TASK";

/** @brief Cihaz base topic'i (orn: "ESP32:94B5552B3E34"). */
static char s_device_base[32];

/** @brief OTA topic prefix'i (orn: "ESP32:94B5552B3E34/ota/"). */
static char s_ota_prefix[64];
static int  s_ota_prefix_len;

/** @brief OTA status publish topic'i. */
static char s_ota_status_topic[64];

/* ── OTA Status Callback ───────────────────────────────────── */

/**
 * @brief OTA manager'dan gelen status mesajlarini MQTT'ye publish eder.
 */
static void ota_status_publish(const char *status_msg)
{
    if (crypto_is_enabled()) {
        uint8_t enc_buf[128 + CRYPTO_OVERHEAD];
        size_t enc_len = 0;
        size_t msg_len = strlen(status_msg);

        if (crypto_encrypt((const uint8_t *)status_msg, msg_len,
                           enc_buf, &enc_len) == ESP_OK) {
            mqtt_manager_publish_bin(s_ota_status_topic, enc_buf, (int)enc_len);
            ESP_LOGI(NET_TAG, "OTA status (sifreli) -> %s", status_msg);
            return;
        }
    }

    mqtt_manager_publish(s_ota_status_topic, status_msg);
    ESP_LOGI(NET_TAG, "OTA status -> %s", status_msg);
}

/* ── MQTT Data Routing ─────────────────────────────────────── */

/**
 * @brief Gelen MQTT mesajlarini topic'e gore OTA handler'lara yonlendirir.
 *
 * Topic esleme:
 *   ESP32:{MAC}/ota/info      -> ota_handle_info()
 *   ESP32:{MAC}/ota/chunk/N   -> ota_handle_chunk(N, ...)
 *   ESP32:{MAC}/ota/command   -> ota_handle_command()
 */
/** @brief OTA chunk decrypt buffer (CHUNK_SIZE + CRC32 + CRYPTO_OVERHEAD). */
static uint8_t s_decrypt_buf[CONFIG_OTA_CHUNK_SIZE + 4 + CRYPTO_OVERHEAD + 64];

static void mqtt_data_handler(const char *topic, int topic_len,
                               const char *data, int data_len)
{
    /* OTA prefix eslesmesi kontrolu */
    if (topic_len <= s_ota_prefix_len ||
        strncmp(topic, s_ota_prefix, s_ota_prefix_len) != 0) {
        return;
    }

    /* Sifreleme aktifse gelen payload'i coz */
    const char *payload = data;
    int payload_len = data_len;

    if (crypto_is_enabled() && data_len > (int)CRYPTO_OVERHEAD) {
        size_t dec_len = 0;
        esp_err_t dec_ret = crypto_decrypt(
            (const uint8_t *)data, data_len, s_decrypt_buf, &dec_len);
        if (dec_ret == ESP_OK) {
            payload = (const char *)s_decrypt_buf;
            payload_len = (int)dec_len;
            ESP_LOGD(NET_TAG, "OTA mesaji cozuldu (%d -> %d byte)",
                     data_len, payload_len);
        } else {
            ESP_LOGE(NET_TAG, "OTA mesaji cozulemedi! (sahte/bozuk?)");
            return;
        }
    }

    /* Prefix sonrasi kalan kisim: "info", "chunk/N", "command" */
    const char *suffix = topic + s_ota_prefix_len;
    int suffix_len = topic_len - s_ota_prefix_len;

    if (suffix_len == 4 && strncmp(suffix, "info", 4) == 0) {
        ota_handle_info(payload, payload_len);

    } else if (suffix_len > 6 && strncmp(suffix, "chunk/", 6) == 0) {
        /* Chunk index'i parse et */
        char idx_buf[8];
        int idx_str_len = suffix_len - 6;
        if (idx_str_len <= 0 || idx_str_len >= (int)sizeof(idx_buf)) {
            ESP_LOGE(NET_TAG, "Gecersiz chunk index uzunlugu");
            return;
        }
        memcpy(idx_buf, suffix + 6, idx_str_len);
        idx_buf[idx_str_len] = '\0';

        int chunk_index = atoi(idx_buf);
        ota_handle_chunk(chunk_index, (const uint8_t *)payload, payload_len);

    } else if (suffix_len == 7 && strncmp(suffix, "command", 7) == 0) {
        ota_handle_command(payload, payload_len);
    }
}

/* ── Network Task ──────────────────────────────────────────── */

static void network_task(void *pvParameter)
{
    int msg_counter   = 0;
    int success_count = 0;
    int fail_count    = 0;
    char msg_buf[128];
    char status_topic[64];

    /* 1) Cihazin STA MAC adresini oku */
    uint8_t mac[6];
    esp_err_t mac_ret = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (mac_ret == ESP_OK) {
        snprintf(s_device_base, sizeof(s_device_base),
                 "ESP32:%02X%02X%02X%02X%02X%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        snprintf(s_device_base, sizeof(s_device_base), "ESP32:UNKNOWN");
        ESP_LOGE(NET_TAG, "MAC adresi okunamadi (err=0x%x)", mac_ret);
    }

    ESP_LOGI(NET_TAG, "Cihaz: %s", s_device_base);

    /* OTA topic'lerini olustur: ESP32:{MAC}/ota/... */
    s_ota_prefix_len = snprintf(s_ota_prefix, sizeof(s_ota_prefix),
                                 "%s/ota/", s_device_base);
    snprintf(s_ota_status_topic, sizeof(s_ota_status_topic),
             "%s/ota/status", s_device_base);

    /* Telemetri status topic */
    snprintf(status_topic, sizeof(status_topic),
             "%s/status", s_device_base);

    /* 2) MQTT broker'a baglan */
    esp_err_t ret = mqtt_manager_init(CONFIG_MQTT_BROKER_URI);
    if (ret != ESP_OK) {
        ESP_LOGE(NET_TAG, "MQTT broker'a baglanamadi, task sonlandiriliyor!");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(NET_TAG, "MQTT baglantisi basarili.");

    /* 2.5) Uygulama seviyesi sifreleme (AES-128-GCM) */
    crypto_init(CONFIG_MQTT_ENCRYPTION_KEY);

    /* 3) Rollback korumasi: MQTT basarili olduktan sonra mark_valid */
    ota_manager_mark_valid();

    /* 4) OTA manager baslatma ve MQTT data callback */
    ota_manager_init(ota_status_publish);
    mqtt_manager_set_data_callback(mqtt_data_handler);

    /* 5) OTA topic'lerine subscribe ol */
    char sub_topic[80];

    snprintf(sub_topic, sizeof(sub_topic), "%s/command", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(NET_TAG, "OTA subscribe -> %s", sub_topic);


    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/info", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(NET_TAG, "OTA subscribe -> %s", sub_topic);

    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/chunk/+", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(NET_TAG, "OTA subscribe -> %s", sub_topic);

    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/command", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(NET_TAG, "OTA subscribe -> %s", sub_topic);

    /* 6) Sonsuz dongu: periyodik telemetri mesaji */
    while (true) {
        msg_counter++;
        snprintf(msg_buf, sizeof(msg_buf), "ESP32 mesaj MUTFAKTA #%d", msg_counter);

        esp_err_t pub_ret = mqtt_manager_publish(status_topic, msg_buf);
        if (pub_ret == ESP_OK) {
            success_count++;
        } else {
            fail_count++;
        }

        ESP_LOGI(NET_TAG,
                 "[%d] toplam=%d | basarili=%d | basarisiz=%d",
                 msg_counter, msg_counter, success_count, fail_count);

        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

/* ── app_main ──────────────────────────────────────────────── */

void app_main(void)
{
    /* WiFi manager baslatma ve baglanti */
    ESP_ERROR_CHECK(wifi_manager_init());
    esp_err_t ret = wifi_manager_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi baglantisi basarili!");

        BaseType_t result = xTaskCreate(
            network_task, "network_task",
            CONFIG_NETWORK_STACK_SIZE, NULL,
            CONFIG_NETWORK_TASK_PRIO, NULL);

        if (result == pdPASS) {
            ESP_LOGI(TAG, "Network task olusturuldu (prio=%d, stack=%d).",
                     CONFIG_NETWORK_TASK_PRIO, CONFIG_NETWORK_STACK_SIZE);
        } else {
            ESP_LOGE(TAG, "Network task olusturulamadi!");
        }
    } else {
        ESP_LOGE(TAG, "WiFi baglantisi basarisiz!");
    }

    log_flash_info();
    log_ram_info();
}
