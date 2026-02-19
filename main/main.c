/**
 * @file main.c
 * @brief Uygulamanin giris noktasi (entry point).
 *
 * ESP-IDF uygulama yasamdongusu bu dosyadaki app_main()
 * fonksiyonu ile baslar. WiFi baglantisi, MQTT mesaj gonderimi
 * ve sistem bilgisi loglama islemlerini ilgili modullere devreder.
 */

#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"
#include "wifi_manager.h"
#include "mqtt_manager.h"
#include "system_info.h"

/** @brief Log mesajlari icin kullanilan etiket. */
static const char *TAG = "APP_MAIN";

/** @brief Network task log etiketi. */
static const char *NET_TAG = "NETWORK_TASK";

/**
 * @brief Network task fonksiyonu.
 *
 * WiFi baglantisi kurulduktan sonra MQTT broker'a baglanir
 * ve her 5 saniyede bir sayac iceren mesaji CONFIG_MQTT_TOPIC
 * uzerine yayinlar. Gonderilen her mesaj loglanir.
 *
 * @param[in] pvParameter Kullanilmiyor.
 */
 static void network_task(void *pvParameter)
 {
     int msg_counter   = 0;
     int success_count = 0;
     int fail_count    = 0;
     char msg_buf[128];
     char topic_buf[64];
 
     // 1) Cihazin STA MAC adresini oku
     uint8_t mac[6];
     esp_err_t mac_ret = esp_read_mac(mac, ESP_MAC_WIFI_STA);
     if (mac_ret == ESP_OK) {
         // Ornek topic: esp32/24A1601234AB/status
         snprintf(topic_buf, sizeof(topic_buf),
                 "ESP32:%02X%02X%02X%02X%02X%02X/status",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
 
         ESP_LOGI(NET_TAG,
                  "Cihaz MAC: %02X:%02X:%02X:%02X:%02X:%02X",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
         ESP_LOGI(NET_TAG, "MQTT topic: %s", topic_buf);
     } else {
         // MAC okunamazsa fallback olarak sabit topic kullan
         ESP_LOGE(NET_TAG,
                  "MAC adresi okunamadi (err=0x%x), CONFIG_MQTT_TOPIC kullanilacak",
                  mac_ret);
         snprintf(topic_buf, sizeof(topic_buf), "%s", CONFIG_MQTT_TOPIC);
     }
 
     // 2) MQTT broker'a baglan
     esp_err_t ret = mqtt_manager_init(CONFIG_MQTT_BROKER_URI);
     if (ret != ESP_OK) {
         ESP_LOGE(NET_TAG, "MQTT broker'a baglanamadi, task sonlandiriliyor!");
         vTaskDelete(NULL);
         return;
     }
    ESP_LOGI(NET_TAG,
             "MQTT baglantisi basarili, periyodik gonderim basliyor...");

     // 3) Command topic'ine subscribe ol
     char cmd_topic[64];
     snprintf(cmd_topic, sizeof(cmd_topic),
              "ESP32:%02X%02X%02X%02X%02X%02X/command",
              mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

     esp_err_t sub_ret = mqtt_manager_subscribe(cmd_topic);
     if (sub_ret == ESP_OK) {
         ESP_LOGI(NET_TAG, "Subscribe basarili -> topic: %s", cmd_topic);
     } else {
         ESP_LOGE(NET_TAG, "Subscribe basarisiz -> topic: %s", cmd_topic);
     }

     // 4) Sonsuz dongu: her 5 saniyede MAC tabanli topic'e mesaj gonder
     while (true) {
         msg_counter++;
         snprintf(msg_buf, sizeof(msg_buf),
                  "ESP32 mesaj #%d", msg_counter);
 
         esp_err_t pub_ret = mqtt_manager_publish(topic_buf, msg_buf);
         if (pub_ret == ESP_OK) {
             success_count++;
             ESP_LOGI(NET_TAG,
                      "[%d] Gonderildi -> topic: %s | mesaj: %s",
                      msg_counter, topic_buf, msg_buf);
         } else {
             fail_count++;
             ESP_LOGE(NET_TAG,
                      "[%d] Gonderilemedi -> topic: %s | mesaj: %s",
                      msg_counter, topic_buf, msg_buf);
         }
 
         ESP_LOGI(NET_TAG,
                  "Istatistik: toplam=%d | basarili=%d | basarisiz=%d",
                  msg_counter, success_count, fail_count);
 
         vTaskDelay(pdMS_TO_TICKS(5000));
     }
 }
/**
 * @brief Uygulama giris fonksiyonu.
 *
 * Calisma sirasi:
 * 1. wifi_manager_init() ile WiFi alt sistemini baslatir.
 * 2. wifi_manager_connect() ile WiFi agina baglanir.
 * 3. network_task olusturur (MQTT baglanti + periyodik publish).
 * 4. log_flash_info() ve log_ram_info() ile sistem bilgilerini yazdirir.
 */
void app_main(void)
{
    /* WiFi manager baslatma ve baglanti */
    ESP_ERROR_CHECK(wifi_manager_init());
    esp_err_t ret = wifi_manager_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi baglantisi basarili!");

        /* Network task: MQTT baglanti ve periyodik mesaj gonderimi */
        BaseType_t result = xTaskCreate(
            network_task,
            "network_task",
            CONFIG_NETWORK_STACK_SIZE,
            NULL,
            CONFIG_NETWORK_TASK_PRIO,
            NULL);
  
        if (result == pdPASS) {
            ESP_LOGI(TAG, "Network task olusturuldu (prio=%d, stack=%d).",
                     CONFIG_NETWORK_TASK_PRIO, CONFIG_NETWORK_STACK_SIZE);
        } else {
            ESP_LOGE(TAG, "Network task olusturulamadi!");
        }
    } else {
        ESP_LOGE(TAG, "WiFi baglantisi basarisiz!");
        // .. reset atmak falan gerekebilir.
    }

    /* Sistem bilgilerini logla */
    log_flash_info();
    log_ram_info();
}
