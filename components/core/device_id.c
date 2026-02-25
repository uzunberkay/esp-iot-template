/**
 * @file device_id.c
 * @brief Cihaz kimligi ve topic prefix implementasyonu.
 */

#include "core/device_id.h"

#include <stdio.h>
#include "esp_mac.h"
#include "esp_log.h"

static const char *TAG = "DEVICE_ID";

int device_id_get_base(char *buf, size_t size)
{
    if (buf == NULL || size < 2) {
        return 0;
    }

    uint8_t mac[6];
    esp_err_t ret = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (ret == ESP_OK) {
        int n = snprintf(buf, size,
                        "ESP32:%02X%02X%02X%02X%02X%02X",
                        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        return n > 0 && (size_t)n < size ? n : 0;
    }

    ESP_LOGE(TAG, "MAC okunamadi (err=0x%x)", ret);
    snprintf(buf, size, "ESP32:UNKNOWN");
    return 12;
}

int device_id_get_ota_prefix(char *buf, size_t size)
{
    if (buf == NULL || size < 2) {
        return 0;
    }

    char base[DEVICE_ID_BASE_MAX];
    if (device_id_get_base(base, sizeof(base)) <= 0) {
        return 0;
    }
    return snprintf(buf, size, "%s/ota/", base);
}

int device_id_get_ota_status_topic(char *buf, size_t size)
{
    if (buf == NULL || size < 2) {
        return 0;
    }

    char base[DEVICE_ID_BASE_MAX];
    if (device_id_get_base(base, sizeof(base)) <= 0) {
        return 0;
    }
    return snprintf(buf, size, "%s/ota/status", base);
}
