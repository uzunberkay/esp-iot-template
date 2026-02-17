/**
 * @file wifi_manager.h
 * @brief WiFi baglanti yonetim modulu public API tanimlari.
 *
 * Bu modul, ESP32 cihazinin WiFi STA modunda bir aga baglanmasini,
 * baglanti durumunun takip edilmesini ve IP adresinin loglanmasini saglar.
 *
 * @note Kullanmadan once wifi_manager_init() ile baslatilmalidir.
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"

/**
 * @brief WiFi manager modulunu baslatir.
 *
 * Asagidaki alt sistemleri sirasiyla initialize eder:
 * - NVS flash (Non-Volatile Storage)
 * - TCP/IP network stack (esp_netif)
 * - Default event loop
 * - WiFi driver (STA modu icin)
 * - WiFi ve IP event handler kayitlari
 *
 * @return
 *      - ESP_OK: Baslatma basarili.
 *      - Diger: Alt sistem hata kodlari (ESP_ERROR_CHECK ile durdurulur).
 */
esp_err_t wifi_manager_init(void);

/**
 * @brief Belirtilen WiFi agina STA modunda baglanir.
 *
 * WiFi yapilandirmasini ayarlar, STA modunu baslatir ve baglanti
 * kurulana ya da maksimum deneme sayisina ulasilana kadar bloklar.
 * Baglanti basarili oldugunda IP adresi log uzerinden yazdirilir.
 *
 * @param[in] ssid     Baglanilacak agin SSID degeri (null-terminated string).
 * @param[in] password Agin sifresi (null-terminated string, WPA2-PSK).
 *
 * @return
 *      - ESP_OK:   Baglanti basarili, IP adresi alindi.
 *      - ESP_FAIL: Maksimum deneme sayisina ulasildi, baglanti kurulamadi.
 */
esp_err_t wifi_manager_connect(const char *ssid, const char *password);

#endif /* WIFI_MANAGER_H */
