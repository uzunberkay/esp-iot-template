# Proje Mimarisi

Bu belge, modüler ESP-IDF projesinin klasor yapisini, modullerin sorumluluklarini, veri akisini ve yeni ozellik ekleme adimlarini aciklar.

## Klasor Yapisi

```
wifi_scanner/
├── main/                    # Uygulama giris noktasi
│   ├── main.c
│   ├── CMakeLists.txt
│   └── Kconfig.projbuild
├── components/
│   ├── core/                 # Cihaz kimligi, topic prefix
│   ├── wifi/                 # WiFi STA driver
│   ├── mqtt/                 # MQTT client driver
│   ├── crypto/               # AES-128-GCM servisi
│   ├── ota/                  # OTA guncelleme servisi
│   ├── system_info/          # Flash/RAM loglama yardimcisi
│   └── app_runner/           # Network task, MQTT routing, OTA glue
├── certs/                    # TLS CA sertifikasi (ca.crt)
└── docs/
    └── ARCHITECTURE.md
```

## Klasorlerin Sorumluluklari

| Component | Sorumluluk |
|-----------|------------|
| **main** | Sadece `app_main()`: WiFi init/connect, `app_runner_start()` cagirisi, sistem bilgisi loglama. Ince giris katmani. |
| **core** | Cihaz base topic uretimi (ESP32:MAC), OTA prefix ve status topic. `device_id_get_base()`, `device_id_get_ota_prefix()`, `device_id_get_ota_status_topic()`. |
| **wifi** | NVS, esp_netif, WiFi STA baslatma ve baglanti. `wifi_manager_init()`, `wifi_manager_connect()`. |
| **mqtt** | MQTT broker baglantisi, publish/subscribe, gelen mesaj icin tek callback. Tasima katmani. |
| **crypto** | AES-128-GCM init/encrypt/decrypt. Uygulama seviyesi sifreleme. |
| **ota** | OTA state machine, info/chunk/command isleme, CRC32/SHA-256, rollback. Tasima bilmez; sadece status callback kullanir. |
| **system_info** | Flash boyutu ve RAM bilgisi loglama. |
| **app_runner** | Network task: MQTT init, crypto init, OTA init, topic subscribe, periyodik telemetri. Gelen MQTT mesajlarini topic suffix'e gore OTA handler'lara yonlendirir; OTA status'u MQTT ile yayinlar. |

## Moduller Arasi Veri Akisi

- **main** → wifi, app_runner, system_info (sadece baslatma ve log).
- **app_runner** → core (device/OTA prefix), mqtt (publish/subscribe/callback), ota (handle_*, init, mark_valid), crypto (encrypt/decrypt).
- **mqtt** → gelen mesaj tek callback ile app_runner'a gider; app_runner topic'e gore ota_handle_* cagirir.
- **ota** → cikti sadece `ota_status_cb_t` callback ile; app_runner bu callback'te MQTT publish (ve gerekirse crypto) yapar.

## Basim Sirasi ve Bagimliliklar

- main: app_runner, wifi, system_info
- app_runner: core, mqtt, ota, crypto
- ota: app_update, mbedtls, json, esp_rom (baska uygulama component'ine bagli degil)
- mqtt: mqtt, esp_tls, esp_http_client
- wifi: esp_wifi, nvs_flash, esp_netif, esp_event
- core: esp_common
- crypto: mbedtls
- system_info: esp_flash, esp_system

## Yeni Ozellik Ekleme

### Yeni bir topic handler eklemek

1. app_runner icinde `mqtt_data_handler` fonksiyonunda OTA prefix kontrolunden sonra yeni bir prefix/suffix kontrolu ekleyin (ornegin `config/` prefix'i icin).
2. Yeni bir servis component'i olusturup handler fonksiyonunu orada implemente edin; app_runner sadece gelen (topic, data, len) degerini bu handler'a iletsin.

### Yeni bir component eklemek

1. `components/<isim>/` altinda `CMakeLists.txt`, public header ve kaynak dosyalari olusturun.
2. `idf_component_register(SRCS ... INCLUDE_DIRS ... REQUIRES ...)` ile sadece kullandiginiz ESP-IDF ve proje component'lerini REQUIRES'e yazin.
3. main veya app_runner'dan yeni component'i REQUIRES ile ekleyip gerekli init/cagriları yapin.

### MQTT router genisletilebilirlik (ileride)

Topic → handler kayit sistemi eklenebilir: `mqtt_router_register(prefix, handler_cb)` ile app_runner gelen mesaji ilgili handler'a yonlendirir. OTA modulu kendi handler'ini register eder; yeni ozellikler de kendi prefix'leri icin register eder.

## Kconfig

WiFi, MQTT, OTA ve network task ayarlari `components/app_runner/Kconfig.projbuild` icinde "IOT Custom Menu" altinda tanimlidir. `idf.py menuconfig` ile bu menuden duzenlenir.

## Build

```bash
idf.py build
```

Sertifika: `certs/ca.crt` mqtt component tarafindan embed edilir; proje kokunde `certs/ca.crt` bulunmali (TLS kullaniliyorsa).
