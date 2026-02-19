/**
 * @file ota_manager.h
 * @brief MQTT tetiklemeli OTA (Over-The-Air) guncelleme modulu API'si.
 *
 * Verilen HTTP/HTTPS URL'inden firmware indirip OTA partition'a yazarak
 * kablosuz firmware guncellemesi saglar. Rollback korumasini destekler.
 *
 * @note OTA islemi baslamadan once WiFi baglantisinin aktif olmasi gerekir.
 */

#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include "esp_err.h"

/**
 * @brief Verilen URL'den firmware indirip OTA guncelleme yapar.
 *
 * HTTP uzerinden firmware binary dosyasini indirir, sonraki OTA
 * partition'a yazar ve basarili olursa cihazi yeniden baslatir.
 *
 * @param[in] firmware_url Firmware binary dosyasinin HTTP/HTTPS adresi.
 *
 * @return
 *      - ESP_OK:   OTA basarili (cihaz yeniden baslatilacak, buraya donulmez).
 *      - ESP_FAIL: Guncelleme basarisiz.
 *      - Diger:    Alt katman hata kodu.
 */
esp_err_t ota_manager_start(const char *firmware_url);

/**
 * @brief Mevcut firmware'i gecerli olarak isaretler (rollback korumasi).
 *
 * OTA sonrasi ilk boot'ta cagrilmalidir. Eger cagrilmazsa,
 * bir sonraki reboot'ta eski firmware'e otomatik geri donulur.
 * Factory partition'dan calisiyorsa herhangi bir islem yapmaz.
 */
void ota_manager_mark_valid(void);

#endif /* OTA_MANAGER_H */
