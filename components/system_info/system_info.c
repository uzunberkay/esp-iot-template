/**
 * @file system_info.c
 * @brief Sistem bilgisi loglama modulu implementasyonu.
 */

#include "system_info.h"

#include "esp_log.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"

static const char *TAG_FLASH = "FLASH_INFO";
static const char *TAG_RAM   = "RAM_INFO";

void log_flash_info(void)
{
    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);
    ESP_LOGE(TAG_FLASH, "Flash boyutu: %lu MB", (unsigned long)(flash_size / (1024 * 1024)));
}

void log_ram_info(void)
{
    size_t total_ram = heap_caps_get_total_size(MALLOC_CAP_8BIT);
    size_t free_ram  = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    ESP_LOGW(TAG_RAM, "Toplam RAM: %lu KB, Bos RAM: %lu KB",
             (unsigned long)(total_ram / 1024),
             (unsigned long)(free_ram / 1024));
}
