# ESP32 WiFi Station Projesi

ESP-IDF v5.5.2 tabanli, moduler yapida bir WiFi STA (Station) uygulamasi.
Cihaz belirlenen WiFi agina baglanir, IP adresini loglar,
MQTT broker'a mesaj gonderir ve **MQTT uzerinden OTA (Over-The-Air)
firmware guncellemesini** destekler.

## Donanim

| Ozellik       | Deger       |
|---------------|-------------|
| MCU           | ESP32       |
| Flash         | 2 MB        |
| Framework     | ESP-IDF 5.5.2 |
| Baglanti      | UART (COM5) |

## Proje Yapisi

```
wifi_scanner/
├── CMakeLists.txt            # Kok CMake dosyasi
├── sdkconfig                 # ESP-IDF konfigurasyonu
├── sdkconfig.defaults        # Varsayilan sdkconfig ayarlari
├── partitions.csv            # OTA destekli ozel partition tablosu
├── README.md                 # Bu dosya
└── main/
    ├── CMakeLists.txt        # Component kaynak dosya listesi
    ├── Kconfig.projbuild     # Ozel menuconfig ayarlari
    ├── main.c                # Uygulama giris noktasi (app_main)
    ├── wifi_manager.h        # WiFi modulu public API
    ├── wifi_manager.c        # WiFi modulu implementasyonu
    ├── mqtt_manager.h        # MQTT modulu public API
    ├── mqtt_manager.c        # MQTT modulu implementasyonu
    ├── ota_manager.h         # OTA guncelleme modulu public API
    ├── ota_manager.c         # OTA guncelleme modulu implementasyonu
    ├── system_info.h         # Sistem bilgisi modulu public API
    └── system_info.c         # Sistem bilgisi implementasyonu
```

## Moduller

### main.c — Giris Noktasi

Sadece `app_main()` fonksiyonunu icerir. Tum islevsellik alt modullere devredilmistir.
Hicbir is mantigi (business logic) barindirmaz.

### wifi_manager (.h / .c) — WiFi Baglanti Yoneticisi

WiFi STA modunda bir aga baglanmayi yonetir.

| Fonksiyon               | Gorev                                                |
|--------------------------|------------------------------------------------------|
| `wifi_manager_init()`    | NVS, TCP/IP stack, event loop, WiFi driver baslatir  |
| `wifi_manager_connect()` | SSID+sifre ile aga baglanir, IP adresi loglar        |

**Dahili bilesenler:**
- `init_nvs()` — NVS flash baslatma (hata durumunda sil-ve-tekrar-dene)
- `wifi_event_handler()` — WiFi ve IP olaylarini isleyen callback
- FreeRTOS EventGroup ile senkronizasyon
- Otomatik yeniden baglanti (retry) mekanizmasi

### mqtt_manager (.h / .c) — MQTT Istemci Yoneticisi

MQTT broker'a baglanti ve mesaj yayinlama (publish) islemlerini yonetir.

| Fonksiyon                           | Gorev                                               |
|-------------------------------------|-----------------------------------------------------|
| `mqtt_manager_init()`               | MQTT istemcisini olusturur ve broker'a baglanir      |
| `mqtt_manager_publish()`            | Belirtilen topic'e QoS 1 ile mesaj yayinlar          |
| `mqtt_manager_subscribe()`          | Belirtilen topic'e abone olur                        |
| `mqtt_manager_set_data_callback()`  | Gelen mesajlar icin callback fonksiyonu kaydeder     |

**Dahili bilesenler:**
- `mqtt_event_handler()` — MQTT olaylarini (connect, disconnect, publish, data, error) isleyen callback
- FreeRTOS EventGroup ile baglanti senkronizasyonu
- 10 saniye baglanti zaman asimi
- `mqtt_data_cb_t` callback mekanizmasi ile gelen mesajlari ust katmana iletme

### ota_manager (.h / .c) — OTA Guncelleme Yoneticisi

MQTT uzerinden tetiklenen kablosuz firmware guncellemesini yonetir.

| Fonksiyon                  | Gorev                                                    |
|----------------------------|----------------------------------------------------------|
| `ota_manager_start()`      | Verilen URL'den firmware indirip OTA partition'a yazar    |
| `ota_manager_mark_valid()` | OTA sonrasi yeni firmware'i gecerli olarak isaretler      |

**Dahili bilesenler:**
- `esp_http_client` ile firmware indirme (chunk bazli)
- `esp_ota_ops` API'si ile OTA partition'a yazma
- Her %10'da bir ilerleme loglama
- Basarili guncelleme sonrasi otomatik reboot
- Rollback korumasi (gecersiz firmware'de otomatik geri donus)

### system_info (.h / .c) — Sistem Bilgisi

| Fonksiyon          | Gorev                                    |
|--------------------|------------------------------------------|
| `log_flash_info()` | Flash chip boyutunu MB cinsinden loglar  |
| `log_ram_info()`   | Toplam ve bos RAM'i KB cinsinden loglar  |

## Sistemin Calisma Sirasi (Detayli)

Asagida, cihaz acildigindan itibaren gerceklesen tum adimlarin sirasi verilmistir.

### Adim 1 — Bootloader ve app_main Cagrisi

```
[Guc Acilir]
    |
    v
[1. Asama Bootloader]  --> Flash'tan 2. asama bootloader'i yukler
    |
    v
[2. Asama Bootloader]  --> Uygulama partition'ini dogrular, app image'i yukler
    |
    v
[FreeRTOS Scheduler]   --> main task olusturulur
    |
    v
[app_main()]           --> Uygulama kodu buradan baslar
```

ESP32 acildiginda once bootloader calisir, ardindan FreeRTOS scheduler
baslatilir ve `app_main()` fonksiyonu cagirilir.

### Adim 2 — wifi_manager_init()

`app_main()` ilk olarak `wifi_manager_init()` fonksiyonunu cagirir.
Bu fonksiyon sirasiyla su alt sistemleri baslatir:

```
wifi_manager_init()
    |
    |-- [1] init_nvs()
    |       |-- nvs_flash_init()
    |       |-- Hata varsa: nvs_flash_erase() + nvs_flash_init()
    |       '-- Sonuc: NVS hazir (WiFi kalibrasyon verisi burada saklanir)
    |
    |-- [2] xEventGroupCreate()
    |       '-- Sonuc: WIFI_CONNECTED_BIT ve WIFI_FAIL_BIT icin EventGroup hazir
    |
    |-- [3] esp_netif_init()
    |       '-- Sonuc: TCP/IP stack (LwIP) baslatildi
    |
    |-- [4] esp_event_loop_create_default()
    |       '-- Sonuc: Sistem event loop'u hazir (WiFi ve IP olaylari icin)
    |
    |-- [5] esp_netif_create_default_wifi_sta()
    |       '-- Sonuc: STA modu icin network interface olusturuldu
    |
    |-- [6] esp_wifi_init()
    |       '-- Sonuc: WiFi driver baslatildi (varsayilan config ile)
    |
    |-- [7] esp_event_handler_instance_register() x2
    |       |-- WIFI_EVENT (tum alt olaylar) --> wifi_event_handler
    |       '-- IP_EVENT (GOT_IP)            --> wifi_event_handler
    |
    '-- return ESP_OK
```

### Adim 3 — wifi_manager_connect()

`app_main()` ikinci olarak `wifi_manager_connect(SSID, PASSWORD)` cagirir.
Bu fonksiyon aga baglanir ve IP alinana kadar bloklar.

```
wifi_manager_connect(ssid, password)
    |
    |-- [1] wifi_config_t yapisina SSID + sifre kopyalanir
    |       '-- Guvenlik: WPA2-PSK minimum seviye
    |
    |-- [2] esp_wifi_set_mode(WIFI_MODE_STA)
    |       '-- Sonuc: WiFi Station moduna gecildi
    |
    |-- [3] esp_wifi_set_config(WIFI_IF_STA, &wifi_config)
    |       '-- Sonuc: SSID ve sifre WiFi driver'a yazildi
    |
    |-- [4] esp_wifi_start()
    |       '-- Sonuc: WiFi donanimi baslatildi
    |       '-- Bu noktada WIFI_EVENT_STA_START olayi tetiklenir
    |
    '-- [5] xEventGroupWaitBits(..., portMAX_DELAY)
            '-- WIFI_CONNECTED_BIT veya WIFI_FAIL_BIT bekler (bloklayici)
```

### Adim 4 — Event Handler Akisi

`esp_wifi_start()` cagirildiginda WiFi donanimi baslar ve event sistemi
uzerinden asagidaki olaylar sirasiyla olusur:

```
[WIFI_EVENT_STA_START]
    |
    '--> wifi_event_handler()
            |-- esp_wifi_connect() cagirilir
            |
            v
    [Access Point ile baglanti denemesi]
            |
            +-- [BASARILI] -----> DHCP ile IP adresi alinir
            |                         |
            |                         v
            |               [IP_EVENT_STA_GOT_IP]
            |                         |
            |                   wifi_event_handler()
            |                         |-- IP adresi loglanir:
            |                         |   "IP adresi alindi: 192.168.1.12"
            |                         |-- s_retry_count = 0
            |                         '-- xEventGroupSetBits(WIFI_CONNECTED_BIT)
            |                                     |
            |                                     v
            |                         [xEventGroupWaitBits() geri doner]
            |                                     |
            |                                     v
            |                         [wifi_manager_connect() --> ESP_OK]
            |
            '-- [BASARISIZ] ----> [WIFI_EVENT_STA_DISCONNECTED]
                                        |
                                  wifi_event_handler()
                                        |
                                  retry_count < max_retry?
                                        |
                                   +----+----+
                                   |         |
                                 [EVET]    [HAYIR]
                                   |         |
                          retry_count++   xEventGroupSetBits(WIFI_FAIL_BIT)
                          esp_wifi_connect()      |
                             (tekrar dene)        v
                                        [wifi_manager_connect() --> ESP_FAIL]
```

### Adim 5 — MQTT Broker Baglantisi ve Mesaj Gonderimi

WiFi baglantisi basarili olduysa, `app_main()` MQTT islemlerini baslatir:

```
app_main() devam ediyor (WiFi basarili)...
    |
    |-- mqtt_manager_init("mqtt://192.168.1.4:1883")
    |       |
    |       |-- [1] xEventGroupCreate()
    |       |       '-- Sonuc: MQTT_CONNECTED_BIT icin EventGroup hazir
    |       |
    |       |-- [2] esp_mqtt_client_init(&mqtt_cfg)
    |       |       '-- Sonuc: MQTT istemci nesnesi olusturuldu
    |       |
    |       |-- [3] esp_mqtt_client_register_event()
    |       |       '-- Sonuc: mqtt_event_handler tum MQTT olaylarina baglandi
    |       |
    |       |-- [4] esp_mqtt_client_start()
    |       |       '-- Sonuc: TCP baglantisi baslatildi
    |       |       '-- Bu noktada MQTT_EVENT_CONNECTED olayi beklenir
    |       |
    |       '-- [5] xEventGroupWaitBits(..., 10 saniye timeout)
    |               |
    |               +-- [BASARILI] --> MQTT_CONNECTED_BIT set edildi
    |               |                   '-- return ESP_OK
    |               |
    |               '-- [TIMEOUT]  --> 10 saniye icerisinde baglanamadi
    |                                   '-- return ESP_FAIL
    |
    '-- mqtt_manager_publish("esp32/status", "Merhaba! ESP32 MQTT ...")
            |
            |-- esp_mqtt_client_publish(client, topic, data, 0, qos=1, retain=0)
            |       '-- Mesaj broker'a QoS 1 ile gonderilir
            |
            '-- [MQTT_EVENT_PUBLISHED] --> mqtt_event_handler loglar:
                    "Mesaj yayinlandi, msg_id=X"
```

### Adim 6 — Sistem Bilgisi Loglama

MQTT islemlerinden sonra `app_main()` sistem bilgilerini loglar:

```
app_main() devam ediyor...
    |
    |-- log_flash_info()
    |       |-- esp_flash_get_size(NULL, &flash_size)
    |       '-- Log: "Flash boyutu: 2 MB"
    |
    '-- log_ram_info()
            |-- heap_caps_get_total_size(MALLOC_CAP_8BIT)
            |-- heap_caps_get_free_size(MALLOC_CAP_8BIT)
            '-- Log: "Toplam RAM: 298 KB, Bos RAM: 231 KB"
```

### Adim 7 — app_main() Sona Erer

`app_main()` fonksiyonu return eder. Ancak bu, uygulamanin
bittigini anlamina gelmez:

- FreeRTOS scheduler calismaya devam eder.
- WiFi baglantisi aktif kalir.
- WiFi event handler arka planda dinlemeye devam eder.
- MQTT istemcisi aktif kalir (broker ile keep-alive).
- Baglanti koparsa, otomatik retry mekanizmasi tekrar devreye girer.

## Ornek Seri Cikti

```
I (430)  WIFI_MANAGER: NVS baslatildi.
I (440)  WIFI_MANAGER: WiFi manager baslatildi.
I (450)  WIFI_MANAGER: WiFi STA modu baslatildi, SSID: SUPERONLINE_Wi-Fi_3GSZ
I (460)  WIFI_MANAGER: WiFi STA basladi, baglaniliyor...
I (860)  wifi:dp: 1, bi: 102400, li: 3, ...
I (900)  wifi:AP's beacon interval = 102400 us, DTIM period = 1
I (2350) esp_netif_handlers: sta ip: 192.168.1.12, mask: 255.255.255.0, gw: 192.168.1.1
I (2350) WIFI_MANAGER: IP adresi alindi: 192.168.1.12
I (2350) WIFI_MANAGER: WiFi agina basariyla baglandi: SUPERONLINE_Wi-Fi_3GSZ
I (2350) APP_MAIN: WiFi baglantisi basarili!
I (2360) MQTT_MANAGER: MQTT istemci baslatildi, broker: mqtt://192.168.1.4:1883
I (2450) MQTT_MANAGER: MQTT broker'a baglandi.
I (2450) MQTT_MANAGER: MQTT broker'a basariyla baglandi: mqtt://192.168.1.4:1883
I (2450) APP_MAIN: MQTT baglantisi basarili!
I (2460) MQTT_MANAGER: Mesaj kuyruga alindi, topic: esp32/status, msg_id: 1
I (2470) MQTT_MANAGER: Mesaj yayinlandi, msg_id=1
E (2480) FLASH_INFO: Flash boyutu: 2 MB
W (2480) RAM_INFO: Toplam RAM: 298 KB, Bos RAM: 231 KB
```

## Kconfig Ayarlari (menuconfig)

`idf.py menuconfig` ile asagidaki degerler degistirilebilir:

| Ayar                      | Varsayilan                 | Aciklama                        |
|---------------------------|----------------------------|---------------------------------|
| `CONFIG_WIFI_SSID`        | `SUPERONLINE_Wi-Fi_3GSZ`  | Baglanilacak WiFi ag adi        |
| `CONFIG_WIFI_PASSWORD`    | `QKNDyEzDh9tY`            | WiFi ag sifresi                 |
| `CONFIG_WIFI_MAX_RETRY`   | `5`                        | Maksimum yeniden baglanti sayisi|
| `CONFIG_MQTT_BROKER_URI`  | `mqtt://192.168.1.4:1883` | MQTT broker adresi              |
| `CONFIG_MQTT_TOPIC`       | `esp32/status`             | Varsayilan MQTT topic           |
| `CONFIG_NETWORK_TASK_PRIO`| `6`                        | Network task onceligi           |
| `CONFIG_NETWORK_STACK_SIZE`| `2048`                    | Network task stack boyutu       |

## Derleme ve Yukleme

```bash
# ESP-IDF ortamini aktif et
. $IDF_PATH/export.sh          # Linux/macOS
. $IDF_PATH/export.ps1         # Windows PowerShell

# Derle
idf.py build

# Flash'a yaz ve seri monitoru ac
idf.py -p COM5 flash monitor
```

## Lisans

Bu proje egitim amacli gelistirilmistir.
