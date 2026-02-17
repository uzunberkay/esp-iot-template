#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "esp_err.h"

/**
 * @brief WiFi manager modülünü başlatır.
 *
 * NVS flash, TCP/IP stack, event loop, WiFi driver ve
 * event handler'ları initialize eder.
 *
 * @return ESP_OK başarılı, aksi halde hata kodu.
 */
esp_err_t wifi_manager_init(void);

/**
 * @brief Belirtilen WiFi ağına STA modunda bağlanır.
 *
 * Bağlantı kurulana veya maksimum deneme sayısına ulaşılana
 * kadar bloklanır. Bağlantı başarılı olursa IP adresi loglanır.
 *
 * @param ssid     Bağlanılacak ağın SSID'si.
 * @param password Ağın şifresi.
 * @return ESP_OK başarılı bağlantı, ESP_FAIL bağlantı kurulamadı.
 */
esp_err_t wifi_manager_connect(const char *ssid, const char *password);

#endif /* WIFI_MANAGER_H */
