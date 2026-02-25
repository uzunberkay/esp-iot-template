/**
 * @file app_runner.c
 * @brief Network task, MQTT data routing ve OTA status publish implementasyonu.
 */

#include "app_runner.h"
#include "core/device_id.h"
#include "mqtt_manager.h"
#include "ota_manager.h"
#include "crypto_utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "APP_RUNNER";

static char s_device_base[DEVICE_ID_BASE_MAX];
static char s_ota_prefix[DEVICE_ID_OTA_PREFIX_MAX];
static int  s_ota_prefix_len;
static char s_ota_status_topic[DEVICE_ID_OTA_STATUS_TOPIC_MAX];

#define DECRYPT_BUF_SIZE (CONFIG_OTA_CHUNK_SIZE + 4 + CRYPTO_OVERHEAD + 64)
static uint8_t s_decrypt_buf[DECRYPT_BUF_SIZE];

static void ota_status_publish(const char *status_msg)
{
    if (crypto_is_enabled()) {
        uint8_t enc_buf[128 + CRYPTO_OVERHEAD];
        size_t enc_len = 0;
        size_t msg_len = strlen(status_msg);

        if (crypto_encrypt((const uint8_t *)status_msg, msg_len,
                           enc_buf, &enc_len) == ESP_OK) {
            mqtt_manager_publish_bin(s_ota_status_topic, enc_buf, (int)enc_len);
            ESP_LOGI(TAG, "OTA status (sifreli) -> %s", status_msg);
            return;
        }
    }

    mqtt_manager_publish(s_ota_status_topic, status_msg);
    ESP_LOGI(TAG, "OTA status -> %s", status_msg);
}

static void mqtt_data_handler(const char *topic, int topic_len,
                              const char *data, int data_len)
{
    if (topic_len <= s_ota_prefix_len ||
        strncmp(topic, s_ota_prefix, s_ota_prefix_len) != 0) {
        return;
    }

    const char *payload = data;
    int payload_len = data_len;

    if (crypto_is_enabled() && data_len > (int)CRYPTO_OVERHEAD) {
        size_t dec_len = 0;
        esp_err_t dec_ret = crypto_decrypt(
            (const uint8_t *)data, data_len, s_decrypt_buf, &dec_len);
        if (dec_ret == ESP_OK) {
            payload = (const char *)s_decrypt_buf;
            payload_len = (int)dec_len;
            ESP_LOGD(TAG, "OTA mesaji cozuldu (%d -> %d byte)",
                     data_len, payload_len);
        } else {
            ESP_LOGE(TAG, "OTA mesaji cozulemedi! (sahte/bozuk?)");
            return;
        }
    }

    const char *suffix = topic + s_ota_prefix_len;
    int suffix_len = topic_len - s_ota_prefix_len;

    if (suffix_len == 4 && strncmp(suffix, "info", 4) == 0) {
        ota_handle_info(payload, payload_len);

    } else if (suffix_len > 6 && strncmp(suffix, "chunk/", 6) == 0) {
        char idx_buf[8];
        int idx_str_len = suffix_len - 6;
        if (idx_str_len <= 0 || idx_str_len >= (int)sizeof(idx_buf)) {
            ESP_LOGE(TAG, "Gecersiz chunk index uzunlugu");
            return;
        }
        memcpy(idx_buf, suffix + 6, (size_t)idx_str_len);
        idx_buf[idx_str_len] = '\0';

        int chunk_index = atoi(idx_buf);
        ota_handle_chunk(chunk_index, (const uint8_t *)payload, payload_len);

    } else if (suffix_len == 7 && strncmp(suffix, "command", 7) == 0) {
        ota_handle_command(payload, payload_len);
    }
}

static void network_task(void *pvParameter)
{
    (void)pvParameter;

    int msg_counter   = 0;
    int success_count = 0;
    int fail_count    = 0;
    char msg_buf[128];
    char status_topic[64];

    if (device_id_get_base(s_device_base, sizeof(s_device_base)) <= 0) {
        ESP_LOGE(TAG, "device_id_get_base basarisiz");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "Cihaz: %s", s_device_base);

    s_ota_prefix_len = device_id_get_ota_prefix(s_ota_prefix, sizeof(s_ota_prefix));
    if (s_ota_prefix_len <= 0) {
        ESP_LOGE(TAG, "device_id_get_ota_prefix basarisiz");
        vTaskDelete(NULL);
        return;
    }

    if (device_id_get_ota_status_topic(s_ota_status_topic, sizeof(s_ota_status_topic)) <= 0) {
        ESP_LOGE(TAG, "device_id_get_ota_status_topic basarisiz");
        vTaskDelete(NULL);
        return;
    }

    snprintf(status_topic, sizeof(status_topic), "%s/status", s_device_base);

    esp_err_t ret = mqtt_manager_init(CONFIG_MQTT_BROKER_URI);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MQTT broker'a baglanamadi, task sonlandiriliyor!");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "MQTT baglantisi basarili.");

    crypto_init(CONFIG_MQTT_ENCRYPTION_KEY);

    ota_manager_mark_valid();

    ret = ota_manager_init(ota_status_publish);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ota_manager_init basarisiz!");
        vTaskDelete(NULL);
        return;
    }
    mqtt_manager_set_data_callback(mqtt_data_handler);

    char sub_topic[80];

    snprintf(sub_topic, sizeof(sub_topic), "%s/command", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(TAG, "OTA subscribe -> %s", sub_topic);

    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/info", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(TAG, "OTA subscribe -> %s", sub_topic);

    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/chunk/+", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(TAG, "OTA subscribe -> %s", sub_topic);

    snprintf(sub_topic, sizeof(sub_topic), "%s/ota/command", s_device_base);
    mqtt_manager_subscribe(sub_topic);
    ESP_LOGI(TAG, "OTA subscribe -> %s", sub_topic);

    while (true) {
        msg_counter++;
        snprintf(msg_buf, sizeof(msg_buf), "ESP32 mesajn BACO123 #%d", msg_counter);

        esp_err_t pub_ret = mqtt_manager_publish(status_topic, msg_buf);
        if (pub_ret == ESP_OK) {
            success_count++;
        } else {
            fail_count++;
        }

        ESP_LOGI(TAG,
                 "[%d] toplam=%d | basarili=%d | basarisiz=%d",
                 msg_counter, msg_counter, success_count, fail_count);

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

esp_err_t app_runner_start(void)
{
    BaseType_t result = xTaskCreate(
        network_task,
        "network_task",
        CONFIG_NETWORK_STACK_SIZE,
        NULL,
        CONFIG_NETWORK_TASK_PRIO,
        NULL);

    if (result == pdPASS) {
        ESP_LOGI(TAG, "Network task olusturuldu (prio=%d, stack=%d).",
                 CONFIG_NETWORK_TASK_PRIO, CONFIG_NETWORK_STACK_SIZE);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "Network task olusturulamadi!");
    return ESP_FAIL;
}
