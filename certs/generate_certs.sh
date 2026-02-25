#!/bin/bash
# Self-signed CA + Server sertifikasi olusturma scripti
# Kullanim: bash generate_certs.sh
#
# Olusturulan dosyalar:
#   ca.key / ca.crt          - Kendi CA'miz (root)
#   server.key / server.crt  - Mosquitto broker icin
#   passwd                   - Mosquitto kullanici/sifre dosyasi

set -e

DAYS_CA=3650
DAYS_SERVER=365
COUNTRY="TR"
ORG="ESP32-OTA"
CA_CN="ESP32-OTA-CA"
SERVER_CN="mqtt-broker"

echo "=== 1/4  CA private key + sertifika ==="
openssl genrsa -out ca.key 2048
openssl req -new -x509 -days $DAYS_CA -key ca.key -out ca.crt \
    -subj "/C=$COUNTRY/O=$ORG/CN=$CA_CN"

echo "=== 2/4  Server private key + CSR ==="
openssl genrsa -out server.key 2048
openssl req -new -key server.key -out server.csr \
    -subj "/C=$COUNTRY/O=$ORG/CN=$SERVER_CN"

echo "=== 3/4  CA ile server sertifikasini imzala ==="
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key \
    -CAcreateserial -out server.crt -days $DAYS_SERVER

rm -f server.csr ca.srl

echo "=== 4/4  Mosquitto kullanici/sifre dosyasi ==="
if command -v mosquitto_passwd &> /dev/null; then
    mosquitto_passwd -c -b passwd esp32 esp32_secure_pass
    mosquitto_passwd -b passwd python_client python_secure_pass
    echo "passwd dosyasi olusturuldu (esp32 + python_client)"
else
    echo "UYARI: mosquitto_passwd bulunamadi."
    echo "  Mosquitto kurulduktan sonra su komutlari calistirin:"
    echo "    mosquitto_passwd -c -b passwd esp32 esp32_secure_pass"
    echo "    mosquitto_passwd -b passwd python_client python_secure_pass"
fi

echo ""
echo "=== Olusturulan dosyalar ==="
ls -la ca.* server.* passwd 2>/dev/null || true
echo ""
echo "ca.crt  -> ESP32'ye gomulecek + Python client'a verilecek"
echo "server.* -> Mosquitto broker icin"
echo "passwd   -> Mosquitto kullanici dogrulamasi icin"
