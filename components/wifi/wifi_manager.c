/**
 * @file wifi_manager.c
 * @brief WiFi baglanti yonetim modulu implementasyonu.
 *
 * NVS baslatma, WiFi STA konfigurasyonu, event handling,
 * otomatik yeniden baglanti (retry) ve IP adresi loglama
 * islemlerini icerir.
 */

#include "wifi_manager.h"

#include <string.h>

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

/** @brief Log mesajlari icin kullanilan etiket. */
static const char *TAG = "WIFI_MANAGER";

/** @name EventGroup Bit Tanimlari
 *  WiFi baglanti durumunu bildirmek icin kullanilan bitler.
 *  @{
 */
/** @brief WiFi basariyla baglandi ve IP adresi alindi. */
#define WIFI_CONNECTED_BIT BIT0
/** @brief Maksimum deneme sayisina ulasildi, baglanti basarisiz. */
#define WIFI_FAIL_BIT      BIT1
/** @} */

/** @brief Baglanti durumu sinyalleri icin FreeRTOS Event Group. */
static EventGroupHandle_t s_wifi_event_group;

/** @brief Mevcut yeniden baglanti deneme sayaci. */
static int s_retry_count = 0;

/** @brief Maksimum yeniden baglanti deneme sayisi (Kconfig ile ayarlanir). */
static int s_max_retry   = CONFIG_WIFI_MAX_RETRY;

/**
 * @brief WiFi ve IP olaylarini isleyen event handler.
 */
static void wifi_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "WiFi STA basladi, baglaniliyor...");
        esp_wifi_connect();

    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_count < s_max_retry) {
            s_retry_count++;
            ESP_LOGW(TAG, "Baglanti kesildi, yeniden deneniyor (%d/%d)...",
                     s_retry_count, s_max_retry);
            esp_wifi_connect();
        } else {
            ESP_LOGE(TAG, "Maksimum deneme sayisina ulasildi, baglanti basarisiz!");
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }

    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "IP adresi alindi: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static esp_err_t init_nvs(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    return ret;
}

esp_err_t wifi_manager_init(void)
{
    ESP_ERROR_CHECK(init_nvs());
    ESP_LOGI(TAG, "NVS baslatildi.");

    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    ESP_LOGI(TAG, "WiFi manager baslatildi.");
    return ESP_OK;
}

esp_err_t wifi_manager_connect(const char *ssid, const char *password)
{
    wifi_config_t wifi_config = {0};

    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi STA modu baslatildi, SSID: %s", ssid);

    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_event_group,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "WiFi agina basariyla baglandi: %s", ssid);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "WiFi agina baglanma basarisiz: %s", ssid);
    return ESP_FAIL;
}
