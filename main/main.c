/**
 * @file main.c
 * @brief Uygulamanin giris noktasi (entry point).
 *
 * WiFi baglantisi, app_runner baslatma ve sistem bilgisi loglama.
 * Tum is mantigi ve network task app_runner ile diger modullere devredilir.
 */

#include "esp_log.h"
#include "esp_err.h"

#ifndef CONFIG_MQTT_POST_WIFI_DELAY_MS
#define CONFIG_MQTT_POST_WIFI_DELAY_MS 3000
#endif
#include "wifi_manager.h"
#include "app_runner.h"
#include "system_info.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "APP_MAIN";

void app_main(void)
{
    ESP_ERROR_CHECK(wifi_manager_init());
    esp_err_t ret = wifi_manager_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi baglantisi basarili!");
        /* Ag stack stabilizasyonu icin kisa bekleme (DNS, routing) */
        vTaskDelay(pdMS_TO_TICKS(CONFIG_MQTT_POST_WIFI_DELAY_MS));

        if (app_runner_start() == ESP_OK) {
            ESP_LOGI(TAG, "App runner baslatildi.");
        } else {
            ESP_LOGE(TAG, "App runner baslatilamadi!");
        }
    } else {
        ESP_LOGE(TAG, "WiFi baglantisi basarisiz!");
    }

    log_flash_info();
    log_ram_info();
}
