/**
 * @file ota_manager.c
 * @brief MQTT tetiklemeli OTA guncelleme modulu implementasyonu.
 *
 * esp_http_client ile firmware indirilir, esp_ota_ops API'si ile
 * OTA partition'a yazilir. Basarili guncelleme sonrasi cihaz
 * otomatik olarak yeniden baslatilir.
 */

#include "ota_manager.h"

#include <string.h>

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "OTA_MANAGER";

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

esp_err_t ota_manager_start(const char *firmware_url)
{
    ESP_LOGI(TAG, "OTA guncelleme baslatiliyor...");
    ESP_LOGI(TAG, "Firmware URL: %s", firmware_url);

    /* HTTP istemci ayarlari */
    esp_http_client_config_t http_cfg = {
        .url = firmware_url,
        .timeout_ms = CONFIG_OTA_HTTP_TIMEOUT_MS,
    };

    esp_http_client_handle_t client = esp_http_client_init(&http_cfg);
    if (client == NULL) {
        ESP_LOGE(TAG, "HTTP istemci olusturulamadi!");
        return ESP_FAIL;
    }

    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP baglanti hatasi: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    int content_length = esp_http_client_fetch_headers(client);
    ESP_LOGI(TAG, "Firmware boyutu: %d byte", content_length);

    /* Hedef OTA partition'i bul */
    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
    if (update_partition == NULL) {
        ESP_LOGE(TAG, "OTA partition bulunamadi!");
        esp_http_client_cleanup(client);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Hedef partition: %s (addr=0x%lx, size=0x%lx)",
             update_partition->label, update_partition->address, update_partition->size);

    /* OTA yazma islemini baslat */
    esp_ota_handle_t ota_handle;
    err = esp_ota_begin(update_partition, OTA_WITH_SEQUENTIAL_WRITES, &ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin hatasi: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    char *buf = malloc(CONFIG_OTA_BUF_SIZE);
    if (buf == NULL) {
        ESP_LOGE(TAG, "Buffer ayrilamadi!");
        esp_ota_abort(ota_handle);
        esp_http_client_cleanup(client);
        return ESP_ERR_NO_MEM;
    }

    int total_read = 0;
    int read_len;
    int last_progress = -1;

    /* Firmware'i chunk'lar halinde indir ve OTA partition'a yaz */
    while (true) {
        read_len = esp_http_client_read(client, buf, CONFIG_OTA_BUF_SIZE);
        if (read_len < 0) {
            ESP_LOGE(TAG, "HTTP okuma hatasi!");
            err = ESP_FAIL;
            break;
        }
        if (read_len == 0) {
            if (esp_http_client_is_complete_data_received(client)) {
                ESP_LOGI(TAG, "Firmware indirme tamamlandi.");
                err = ESP_OK;
                break;
            }
            continue;
        }

        err = esp_ota_write(ota_handle, buf, read_len);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_write hatasi: %s", esp_err_to_name(err));
            break;
        }

        total_read += read_len;

        /* Her %10'da bir ilerleme logla */
        if (content_length > 0) {
            int progress = (int)((int64_t)total_read * 100 / content_length);
            if (progress / 10 != last_progress / 10) {
                ESP_LOGI(TAG, "Ilerleme: %d%% (%d / %d byte)",
                         progress, total_read, content_length);
                last_progress = progress;
            }
        }
    }

    free(buf);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Firmware indirme basarisiz, OTA iptal ediliyor.");
        esp_ota_abort(ota_handle);
        return err;
    }

    /* OTA yazma islemini tamamla ve dogrula */
    err = esp_ota_end(ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_end hatasi (image gecersiz?): %s", esp_err_to_name(err));
        return err;
    }

    /* Boot partition'i yeni firmware'e ayarla */
    err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Boot partition ayarlanamadi: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "OTA guncelleme basarili! Cihaz yeniden baslatiliyor...");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();

    return ESP_OK;
}
