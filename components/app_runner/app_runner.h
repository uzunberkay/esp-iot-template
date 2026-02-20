/**
 * @file app_runner.h
 * @brief Uygulama orkestrasyonu: network task, MQTT routing, OTA glue.
 *
 * MQTT init, crypto init, OTA init, topic subscribe ve periyodik
 * telemetri dongusunu baslatir. Gelen MQTT mesajlarini topic'e gore
 * OTA handler'lara yonlendirir.
 */

#ifndef APP_RUNNER_H
#define APP_RUNNER_H

#include "esp_err.h"

/**
 * @brief Network task'i baslatir (MQTT, OTA, telemetri dongusu).
 *
 * Task icinde: device_id alinir, MQTT broker'a baglanilir, crypto ve OTA
 * baslatilir, OTA topic'lerine subscribe olunur, periyodik status
 * mesajlari gonderilir.
 *
 * @return pdPASS ise task olusturuldu, aksi halde hata.
 */
esp_err_t app_runner_start(void);

#endif /* APP_RUNNER_H */
