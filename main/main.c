/**
 * @file main.c
 * @brief Uygulamanin giris noktasi (entry point).
 *
 * ESP-IDF uygulama yasamdongusu bu dosyadaki app_main()
 * fonksiyonu ile baslar. WiFi baglantisi, MQTT mesaj gonderimi
 * ve sistem bilgisi loglama islemlerini ilgili modullere devreder.
 */

#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi_manager.h"
#include "mqtt_manager.h"
#include "system_info.h"

/** @brief Log mesajlari icin kullanilan etiket. */
static const char *TAG = "APP_MAIN";

/** @brief Network task log etiketi. */
static const char *NET_TAG = "NETWORK_TASK";

/**
 * @brief Network task fonksiyonu.
 *
 * WiFi baglantisi kurulduktan sonra MQTT broker'a baglanir
 * ve her 5 saniyede bir sayac iceren mesaji CONFIG_MQTT_TOPIC
 * uzerine yayinlar. Gonderilen her mesaj loglanir.
 *
 * @param[in] pvParameter Kullanilmiyor.
 */
static void network_task(void *pvParameter)
{
    int msg_counter  = 0;
    int success_count = 0;
    int fail_count    = 0;
    char msg_buf[128];

    /* MQTT broker'a baglan */
    esp_err_t ret = mqtt_manager_init(CONFIG_MQTT_BROKER_URI);
    if (ret != ESP_OK) {
        ESP_LOGE(NET_TAG, "MQTT broker'a baglanamadi, task sonlandiriliyor!");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(NET_TAG, "MQTT baglantisi basarili, periyodik gonderim basliyor...");

    /* Sonsuz dongu: her 5 saniyede mesaj gonder */
    while (true) {
        msg_counter++;
        snprintf(msg_buf, sizeof(msg_buf), "ESP32 mesaj #%d", msg_counter);

        esp_err_t pub_ret = mqtt_manager_publish(CONFIG_MQTT_TOPIC, msg_buf);
        if (pub_ret == ESP_OK) {
            success_count++;
            ESP_LOGI(NET_TAG, "[%d] Gonderildi -> topic: %s | mesaj: %s",
                     msg_counter, CONFIG_MQTT_TOPIC, msg_buf);
        } else {
            fail_count++;
            ESP_LOGE(NET_TAG, "[%d] Gonderilemedi -> topic: %s | mesaj: %s",
                     msg_counter, CONFIG_MQTT_TOPIC, msg_buf);
        }

        ESP_LOGI(NET_TAG, "Istatistik: toplam=%d | basarili=%d | basarisiz=%d",
                 msg_counter, success_count, fail_count);

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/**
 * @brief Uygulama giris fonksiyonu.
 *
 * Calisma sirasi:
 * 1. wifi_manager_init() ile WiFi alt sistemini baslatir.
 * 2. wifi_manager_connect() ile WiFi agina baglanir.
 * 3. network_task olusturur (MQTT baglanti + periyodik publish).
 * 4. log_flash_info() ve log_ram_info() ile sistem bilgilerini yazdirir.
 */
void app_main(void)
{
    /* WiFi manager baslatma ve baglanti */
    ESP_ERROR_CHECK(wifi_manager_init());
    esp_err_t ret = wifi_manager_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi baglantisi basarili!");

        /* Network task: MQTT baglanti ve periyodik mesaj gonderimi */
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
        } else {
            ESP_LOGE(TAG, "Network task olusturulamadi!");
        }
    } else {
        ESP_LOGE(TAG, "WiFi baglantisi basarisiz!");
    }

    /* Sistem bilgilerini logla */
    log_flash_info();
    log_ram_info();
}
