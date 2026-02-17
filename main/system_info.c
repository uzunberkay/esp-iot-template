/**
 * @file system_info.c
 * @brief Sistem bilgisi loglama modulu implementasyonu.
 *
 * Flash ve RAM bilgilerini okuyan ve seri port uzerinden
 * loglayan fonksiyonlarin gerceklemesini icerir.
 */

#include "system_info.h"

#include "esp_log.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"

/** @brief Flash bilgisi log mesajlari icin etiket. */
static const char *TAG_FLASH = "FLASH_INFO";

/** @brief RAM bilgisi log mesajlari icin etiket. */
static const char *TAG_RAM   = "RAM_INFO";

/**
 * @brief Flash bellek boyutunu loglar.
 * @see system_info.h dosyasindaki detayli aciklama.
 */
void log_flash_info(void)
{
    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);
    ESP_LOGE(TAG_FLASH, "Flash boyutu: %lu MB", flash_size / (1024 * 1024));
}

/**
 * @brief Toplam ve kullanilabilir RAM bilgisini loglar.
 * @see system_info.h dosyasindaki detayli aciklama.
 */
void log_ram_info(void)
{
    size_t total_ram = heap_caps_get_total_size(MALLOC_CAP_8BIT);
    size_t free_ram  = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    ESP_LOGW(TAG_RAM, "Toplam RAM: %lu KB, Bos RAM: %lu KB",
             (unsigned long)(total_ram / 1024),
             (unsigned long)(free_ram / 1024));
}
