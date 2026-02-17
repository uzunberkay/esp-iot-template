#include <stdio.h>
#include "esp_log.h"
#include "wifi_manager.h"
#include "system_info.h"

static const char *TAG = "APP_MAIN";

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
