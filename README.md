# ESP32 WiFi Station + MQTT OTA Projesi

ESP-IDF v5.5.2 tabanli, moduler yapida bir WiFi STA (Station) uygulamasi.
Cihaz belirlenen WiFi agina baglanir, MQTT broker'a mesaj gonderir ve
**MQTT uzerinden chunk-bazli, handshake protokollu OTA firmware guncellemesini**
destekler.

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
    ├── main.c                # Uygulama giris noktasi + OTA topic routing
    ├── wifi_manager.h/.c     # WiFi STA baglanti yonetimi
    ├── mqtt_manager.h/.c     # MQTT istemci yonetimi
    ├── ota_manager.h/.c      # Chunk-bazli MQTT OTA modulu
    └── system_info.h/.c      # Flash/RAM bilgisi loglama
```

## Moduller

### wifi_manager — WiFi Baglanti Yoneticisi

| Fonksiyon               | Gorev                                                |
|--------------------------|------------------------------------------------------|
| `wifi_manager_init()`    | NVS, TCP/IP stack, event loop, WiFi driver baslatir  |
| `wifi_manager_connect()` | SSID+sifre ile aga baglanir, IP adresi loglar        |

### mqtt_manager — MQTT Istemci Yoneticisi

| Fonksiyon                           | Gorev                                               |
|-------------------------------------|-----------------------------------------------------|
| `mqtt_manager_init()`               | MQTT istemcisini olusturur ve broker'a baglanir      |
| `mqtt_manager_publish()`            | Topic'e QoS 1 ile string mesaj yayinlar              |
| `mqtt_manager_publish_bin()`        | Topic'e QoS 1 ile binary veri yayinlar               |
| `mqtt_manager_subscribe()`          | Topic'e abone olur                                   |
| `mqtt_manager_set_data_callback()`  | Gelen mesajlar icin callback kaydeder                |

### ota_manager — Chunk-Bazli MQTT OTA Yoneticisi

| Fonksiyon                  | Gorev                                                    |
|----------------------------|----------------------------------------------------------|
| `ota_manager_init()`       | OTA state machine'i baslatir, status callback kaydeder   |
| `ota_handle_info()`        | Firmware bilgisi JSON'unu isler, OTA partition hazirlar   |
| `ota_handle_chunk()`       | CRC32 dogrula, flash'a yaz, SHA-256 guncelle, ACK gonder |
| `ota_handle_command()`     | verify/reboot/abort komutlarini isler                    |
| `ota_manager_mark_valid()` | OTA sonrasi firmware'i gecerli isaretler (rollback)       |

### system_info — Sistem Bilgisi

| Fonksiyon          | Gorev                                    |
|--------------------|------------------------------------------|
| `log_flash_info()` | Flash chip boyutunu MB cinsinden loglar  |
| `log_ram_info()`   | Toplam ve bos RAM'i KB cinsinden loglar  |

## OTA Sistemi

### Mimari

```
Python Client                    MQTT Broker                   ESP32
    |                                |                            |
    |-- info (JSON) ---------------→ |---------------------------→ |
    |                                |                            | esp_ota_begin()
    | ←-- "ready" ------------------|←----------------------------| 
    |                                |                            |
    |-- chunk/0 [CRC32+data] -----→ |---------------------------→ |
    |                                |                            | CRC32 dogrula
    |                                |                            | esp_ota_write()
    |                                |                            | SHA-256 update
    | ←-- "ack:0" ------------------|←----------------------------| 
    |                                |                            |
    |-- chunk/1 [CRC32+data] -----→ |---------------------------→ |
    | ←-- "ack:1" ------------------|←----------------------------| 
    |   ... (tum chunk'lar icin)     |                            |
    |                                |                            |
    |-- "verify" -----------------→ |---------------------------→ |
    |                                |                            | esp_ota_end()
    |                                |                            | SHA-256 karsilastir
    | ←-- "success" ----------------|←----------------------------| 
    |                                |                            |
    |-- "reboot" -----------------→ |---------------------------→ |
    |                                |                            | set_boot_partition()
    |                                |                            | esp_restart()
```

### MQTT Topic Yapisi

Device ID formati: `ESP32_AABBCCDDEEFF` (MAC adresinden turetilir)

| Topic                            | Yon     | Icerik                                 |
|----------------------------------|---------|----------------------------------------|
| `ota/{device_id}/info`           | PC→ESP  | Firmware bilgisi (JSON)                |
| `ota/{device_id}/chunk/{index}`  | PC→ESP  | [4B CRC32 LE] + [firmware data]        |
| `ota/{device_id}/command`        | PC→ESP  | `verify`, `reboot`, `abort`            |
| `ota/{device_id}/status`         | ESP→PC  | `ready`, `ack:N`, `nack:N`, `success`, `error:...` |

### Info JSON Formati

```json
{
    "file_name": "wifi_scanner.bin",
    "file_size": 524288,
    "md5": "d41d8cd98f00b204e9800998ecf8427e",
    "sha256": "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "total_chunks": 128,
    "chunk_size": 4096
}
```

### Chunk Paket Formati

```
MQTT Payload: [CRC32_LE (4 byte)] [Firmware Data (N byte)]
                  |                        |
                  └── esp_crc32_le(data) ──┘
```

### Guvenlik Katmanlari

| Katman                | Aciklama                                        |
|-----------------------|-------------------------------------------------|
| Per-chunk CRC32       | Her paketin transport butunlugu                 |
| SHA-256 (toplam)      | Firmware'in kriptografik butunluk dogrulamasi    |
| ACK/NACK handshake    | Kayip/bozuk paketlerin tespiti ve tekrar isteme  |
| Sequence kontrolu     | Paket sirasinin dogru oldugu garanti edilir       |
| Duplicate korumasi    | QoS 1 duplicate chunk'lar tekrar yazilmaz         |
| esp_ota_end()         | ESP-IDF image header dogrulama                   |
| Rollback              | Basarisiz firmware'de otomatik geri donus         |

### State Machine

```
IDLE → (info) → PREPARING → (begin OK) → RECEIVING → (chunks+ACK)
                                              ↓
                                         (verify) → VERIFYING → (SHA OK) → COMPLETE → (reboot)
                                              ↓                     ↓
                                         (abort/timeout)       (error) → IDLE
```

### Rollback Korumasi

`mark_valid()` **MQTT basariyla baglandiktan sonra** cagrilir (app_main basinda degil).
Boylece yeni firmware WiFi+MQTT'ye baglanamiyorsa valid isaretlenmez ve bir sonraki
reboot'ta otomatik olarak eski firmware'e donulur.

### Partition Tablosu (2MB Flash)

| Partition  | Offset   | Boyut  | Aciklama              |
|------------|----------|--------|-----------------------|
| nvs        | 0x9000   | 16 KB  | Non-volatile storage  |
| otadata    | 0xD000   | 8 KB   | OTA secim verisi      |
| phy_init   | 0xF000   | 4 KB   | PHY kalibrasyon       |
| ota_0      | 0x10000  | 960 KB | Uygulama slot 1       |
| ota_1      | 0x100000 | 960 KB | Uygulama slot 2       |

## OTA Kullanimi

### 1. Firmware Derle

```bash
idf.py fullclean && idf.py build
```

### 2. Python OTA Istemcisini Baslat

```bash
cd d:\ota
pip install -r requirements.txt
python main.py
```

### 3. OTA Guncelleme Yap

1. Python istemcide broker adresini ve portu girin, "Baglan" tiklayin
2. Device ID olarak ESP32'nin MAC tabanli ID'sini girin (seri ciktida gorulur)
3. `build/wifi_scanner.bin` dosyasini secin
4. "OTA Baslat" tiklayin
5. Ilerlemeyi takip edin, basarili olursa cihaz otomatik reboot yapar

## Kconfig Ayarlari

| Ayar                        | Varsayilan                 | Aciklama                        |
|-----------------------------|----------------------------|---------------------------------|
| `CONFIG_WIFI_SSID`          | `SUPERONLINE_Wi-Fi_3GSZ`  | WiFi ag adi                     |
| `CONFIG_WIFI_PASSWORD`      | `QKNDyEzDh9tY`            | WiFi sifresi                    |
| `CONFIG_WIFI_MAX_RETRY`     | `5`                        | Maks WiFi deneme sayisi         |
| `CONFIG_MQTT_BROKER_URI`    | `mqtt://192.168.1.4:1883` | MQTT broker adresi              |
| `CONFIG_OTA_CHUNK_SIZE`     | `4096`                     | OTA chunk boyutu (byte)         |
| `CONFIG_OTA_MQTT_BUF_SIZE`  | `4300`                     | MQTT buffer boyutu              |
| `CONFIG_OTA_TASK_STACK_SIZE` | `8192`                    | OTA task stack boyutu           |

## Derleme ve Yukleme

```bash
. $IDF_PATH/export.sh          # Linux/macOS
. $IDF_PATH/export.ps1         # Windows PowerShell

idf.py build
idf.py -p COM5 flash monitor
```

## Lisans

Bu proje egitim amacli gelistirilmistir.
