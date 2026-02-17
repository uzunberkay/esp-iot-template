/**
 * @file main.c
 * @brief Uygulamanin giris noktasi (entry point).
 *
 * ESP-IDF uygulama yasamdongusu bu dosyadaki app_main()
 * fonksiyonu ile baslar. WiFi baglantisi ve sistem bilgisi
 * loglama islemlerini ilgili modullere devreder.
 */

#include <stdio.h>
#include "esp_log.h"
#include "wifi_manager.h"
#include "system_info.h"

/** @brief Log mesajlari icin kullanilan etiket. */
static const char *TAG = "APP_MAIN";

/**
 * @brief Uygulama giris fonksiyonu.
 *
 * Calisma sirasi:
 * 1. wifi_manager_init() ile WiFi alt sistemini baslatir.
 * 2. wifi_manager_connect() ile Kconfig'de tanimli SSID ve sifre
 *    kullanarak WiFi agina baglanir.
 * 3. Baglanti sonucunu loglar.
 * 4. log_flash_info() ve log_ram_info() ile sistem bilgilerini yazdirir.
 */
void app_main(void)
{
    /* WiFi manager baslatma ve baglanti */
    ESP_ERROR_CHECK(wifi_manager_init());
    esp_err_t ret = wifi_manager_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi baglantisi basarili!");
    } else {
        ESP_LOGE(TAG, "WiFi baglantisi basarisiz!");
    }

    /* Sistem bilgilerini logla */
    log_flash_info();
    log_ram_info();
}
