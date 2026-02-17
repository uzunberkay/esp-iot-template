/**
 * @file system_info.h
 * @brief Sistem bilgisi loglama modulu public API tanimlari.
 *
 * Flash bellek boyutu ve RAM kullanim bilgilerini
 * seri port uzerinden loglamak icin fonksiyonlar sunar.
 */

#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

/**
 * @brief Flash bellek boyutunu loglar.
 *
 * esp_flash_get_size() fonksiyonu ile flash chip boyutunu okur
 * ve megabayt (MB) cinsinden ESP_LOGE ile yazdirir.
 */
void log_flash_info(void);

/**
 * @brief Toplam ve kullanilabilir RAM bilgisini loglar.
 *
 * heap_caps API kullanarak 8-bit erisilebilir bellek havuzunun
 * toplam ve bos kapasitesini kilobayt (KB) cinsinden ESP_LOGW ile yazdirir.
 */
void log_ram_info(void);

#endif /* SYSTEM_INFO_H */
