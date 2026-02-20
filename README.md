# esp-iot-template

ESP-IDF tabanlı, modüler yapıda bir **IoT cihaz başlangıç şablonu (starter template)**. WiFi, MQTT, OTA firmware güncelleme ve uygulama katmanı şifreleme içerir; yeni IoT projeleri için temel altyapı olarak kullanılabilir.

## Bu Proje Ne İş Yapar?




### Özellikler

| Özellik | Açıklama |
|---------|----------|
| **WiFi STA** | NVS, TCP/IP stack, otomatik yeniden deneme |
| **MQTT** | Broker bağlantısı, publish/subscribe, TLS desteği |
| **OTA** | MQTT üzerinden chunk tabanlı firmware güncelleme (CRC32, SHA-256, rollback) |
| **Uygulama Şifreleme** | AES-128-GCM ile MQTT payload şifreleme (opsiyonel) |
| **Modüler Mimari** | ESP-IDF components ile ayrık modüller |

## Donanım

| Özellik | Değer |
|---------|-------|
| MCU | ESP32 |
| Flash | 2 MB (OTA için çift partition) |
| Framework | ESP-IDF 5.5.x |

## Proje Yapısı

```
esp-iot-template/
├── main/                      # Sadece app_main (ince giriş katmanı)
│   ├── main.c
│   └── CMakeLists.txt
├── components/
│   ├── core/                  # Cihaz kimliği, topic prefix (ESP32:MAC)
│   ├── wifi/                  # WiFi STA init & connect
│   ├── mqtt_manager/          # MQTT istemci
│   ├── crypto_utils/          # AES-128-GCM uygulama şifrelemesi
│   ├── ota/                   # MQTT chunk OTA
│   ├── system_info/           # Flash/RAM loglama
│   └── app_runner/            # Network task, MQTT routing, OTA glue
├── certs/                     # TLS CA sertifikası (ca.crt)
└── docs/
    └── ARCHITECTURE.md        # Detaylı mimari dokümantasyonu
```

## Modüller

| Component | Sorumluluk |
|-----------|------------|
| **main** | WiFi init/connect, app_runner başlatma, log_flash_info / log_ram_info |
| **core** | Cihaz base topic (ESP32:MAC), OTA prefix, status topic üretimi |
| **wifi** | NVS, esp_netif, WiFi STA bağlantısı |
| **mqtt_manager** | MQTT broker bağlantısı, publish/subscribe, data callback |
| **crypto_utils** | AES-128-GCM init/encrypt/decrypt |
| **ota** | OTA state machine, info/chunk/command işleme, CRC32, SHA-256, rollback |
| **system_info** | Flash ve RAM bilgisi loglama |
| **app_runner** | Network task, MQTT init, OTA init, topic subscribe, periyodik telemetri |

## OTA Sistemi

Device ID: `ESP32:XXXXXXXXXXXX` (MAC tabanlı)

| Topic | Yön | İçerik |
|-------|-----|--------|
| `ESP32:MAC/ota/info` | PC→ESP | Firmware bilgisi (JSON) |
| `ESP32:MAC/ota/chunk/N` | PC→ESP | [4B CRC32] + firmware data |
| `ESP32:MAC/ota/command` | PC→ESP | `verify`, `reboot`, `abort` |
| `ESP32:MAC/ota/status` | ESP→PC | `ready`, `ack:N`, `success`, `error:...` |

Protokol akışı: **info** → **ready** → chunk + ACK → **verify** → **success** → **reboot**

## Yapılandırma

`idf.py menuconfig` → **IOT Custom Menu** altından WiFi SSID/şifre, MQTT broker URI, OTA chunk boyutu vb. ayarlanır.

## Derleme ve Yükleme

```bash
idf.py build
idf.py -p COMx flash monitor
```

TLS kullanıyorsanız `certs/ca.crt` dosyasının proje kökünde bulunması gerekir.


