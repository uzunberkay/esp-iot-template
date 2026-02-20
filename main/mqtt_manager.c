/**
 * @file mqtt_manager.c
 * @brief MQTT istemci yonetim modulu implementasyonu.
 *
 * ESP-IDF esp_mqtt kutuphanesi ile MQTT broker'a baglanti,
 * event handling ve mesaj yayinlama (publish) islemlerini icerir.
 */

#include "mqtt_manager.h"

#include <string.h>

#include "esp_log.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

extern const uint8_t ca_cert_start[] asm("_binary_ca_crt_start");
extern const uint8_t ca_cert_end[]   asm("_binary_ca_crt_end");

/** @brief Log mesajlari icin kullanilan etiket. */
static const char *TAG = "MQTT_MANAGER";

/** @brief MQTT broker'a basariyla baglandi. */
#define MQTT_CONNECTED_BIT BIT0

/** @brief MQTT baglantisi basarisiz oldu. */
#define MQTT_FAIL_BIT      BIT1

/** @brief Baglanti durumu sinyalleri icin FreeRTOS Event Group. */
static EventGroupHandle_t s_mqtt_event_group;

/** @brief MQTT istemci handle'i (publish islemleri icin saklanir). */
static esp_mqtt_client_handle_t s_mqtt_client = NULL;

/** @brief Kullanici tarafindan kaydedilen veri callback'i. */
static mqtt_data_cb_t s_data_callback = NULL;

/**
 * @brief MQTT olaylarini isleyen event handler.
 *
 * Asagidaki olaylari yakalar ve isler:
 * - @c MQTT_EVENT_CONNECTED: Broker'a baglanildiginda sinyal gonderir.
 * - @c MQTT_EVENT_DISCONNECTED: Baglanti kopmasini loglar.
 * - @c MQTT_EVENT_ERROR: Hata durumlarini loglar.
 * - @c MQTT_EVENT_PUBLISHED: Mesaj basariyla yayinlandiginda loglar.
 *
 * @param[in] handler_args Kullanici verisi (kullanilmiyor).
 * @param[in] base         Olay tabani (MQTT_EVENTS).
 * @param[in] event_id     Olay kimlik numarasi.
 * @param[in] event_data   MQTT olayina ozel veri yapisi isaretcisi.
 */
static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch (event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT broker'a baglandi.");
        xEventGroupSetBits(s_mqtt_event_group, MQTT_CONNECTED_BIT);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT broker baglantisi kesildi.");
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "Mesaj yayinlandi, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "Topic'e abone olundu, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_DATA: {
        bool is_binary = false;
        for (int i = 0; i <= event->topic_len - 7; i++) {
            if (memcmp(event->topic + i, "/chunk/", 7) == 0) {
                is_binary = true;
                break;
            }
        }

        if (is_binary) {
            ESP_LOGI(TAG, "Chunk alindi: %.*s (%d byte)",
                     event->topic_len, event->topic, event->data_len);
        } else {
            ESP_LOGI(TAG, "Mesaj alindi!");
            ESP_LOGI(TAG, "  Topic : %.*s", event->topic_len, event->topic);
            ESP_LOGI(TAG, "  Len   : %d", event->data_len);
            ESP_LOGI(TAG, "  Data  : %.*s", event->data_len, event->data);
        }

        if (s_data_callback) {
            s_data_callback(event->topic, event->topic_len,
                            event->data, event->data_len);
        }
        break;
    }

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT hatasi olustu.");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGE(TAG, "TCP transport hatasi: 0x%x",
                     event->error_handle->esp_tls_last_esp_err);
        }
        break;

    default:
        ESP_LOGD(TAG, "MQTT olay id: %d", (int)event_id);
        break;
    }
}

/**
 * @brief MQTT istemcisini baslatir ve broker'a baglanir.
 * @see mqtt_manager.h dosyasindaki detayli aciklama.
 */
esp_err_t mqtt_manager_init(const char *broker_uri)
{
    s_mqtt_event_group = xEventGroupCreate();

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = broker_uri,
        .buffer.size = CONFIG_OTA_MQTT_BUF_SIZE,
        .buffer.out_size = CONFIG_OTA_MQTT_BUF_SIZE,
    };

    /* TLS: URI "mqtts://" ile basliyorsa CA sertifikasini kullan */
    if (strncmp(broker_uri, "mqtts://", 8) == 0) {
        mqtt_cfg.broker.verification.certificate = (const char *)ca_cert_start;
        ESP_LOGI(TAG, "TLS etkin — CA sertifikasi yuklendi.");
    }

    /* Kimlik dogrulama */
    mqtt_cfg.credentials.username = CONFIG_MQTT_USERNAME;
    mqtt_cfg.credentials.authentication.password = CONFIG_MQTT_PASSWORD;

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "MQTT istemci olusturulamadi!");
        return ESP_FAIL;
    }

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(
        s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));

    ESP_ERROR_CHECK(esp_mqtt_client_start(s_mqtt_client));
    ESP_LOGI(TAG, "MQTT istemci baslatildi, broker: %s", broker_uri);

    EventBits_t bits = xEventGroupWaitBits(
        s_mqtt_event_group,
        MQTT_CONNECTED_BIT | MQTT_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(10000));

    if (bits & MQTT_CONNECTED_BIT) {
        ESP_LOGI(TAG, "MQTT broker'a basariyla baglandi: %s", broker_uri);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "MQTT broker'a baglanma zaman asimina ugradi: %s", broker_uri);
    return ESP_FAIL;
}

/**
 * @brief Belirtilen topic'e bir MQTT mesaji yayinlar.
 * @see mqtt_manager.h dosyasindaki detayli aciklama.
 */
esp_err_t mqtt_manager_publish(const char *topic, const char *data)
{
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "MQTT istemci baslatilmamis!");
        return ESP_FAIL;
    }

    int msg_id = esp_mqtt_client_publish(s_mqtt_client, topic, data, 0, 1, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Mesaj gonderilemedi, topic: %s", topic);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Mesaj kuyruga alindi, topic: %s, msg_id: %d", topic, msg_id);
    return ESP_OK;
}

/**
 * @brief Belirtilen topic'e abone olur (subscribe).
 * @see mqtt_manager.h dosyasindaki detayli aciklama.
 */
esp_err_t mqtt_manager_subscribe(const char *topic)
{
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "MQTT istemci baslatilmamis!");
        return ESP_FAIL;
    }

    int msg_id = esp_mqtt_client_subscribe(s_mqtt_client, topic, 1);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Subscribe basarisiz, topic: %s", topic);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Subscribe kuyruga alindi, topic: %s, msg_id: %d", topic, msg_id);
    return ESP_OK;
}

/**
 * @brief Belirtilen topic'e binary veri yayinlar.
 * @see mqtt_manager.h dosyasindaki detayli aciklama.
 */
esp_err_t mqtt_manager_publish_bin(const char *topic, const void *data, int len)
{
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "MQTT istemci baslatilmamis!");
        return ESP_FAIL;
    }

    int msg_id = esp_mqtt_client_publish(s_mqtt_client, topic, data, len, 1, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Mesaj gonderilemedi, topic: %s", topic);
        return ESP_FAIL;
    }

    return ESP_OK;
}

/**
 * @brief Gelen MQTT mesajlari icin callback kaydeder.
 * @see mqtt_manager.h dosyasindaki detayli aciklama.
 */
void mqtt_manager_set_data_callback(mqtt_data_cb_t callback)
{
    s_data_callback = callback;
}
