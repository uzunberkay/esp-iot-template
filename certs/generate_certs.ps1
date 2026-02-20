# Self-signed CA + Server sertifikasi olusturma scripti (PowerShell / Windows)
# Kullanim: .\generate_certs.ps1
# Gereksinim: openssl (Git for Windows veya standalone OpenSSL)

$ErrorActionPreference = "Stop"

$DAYS_CA = 3650
$DAYS_SERVER = 365
$COUNTRY = "TR"
$ORG = "ESP32-OTA"
$CA_CN = "ESP32-OTA-CA"
$SERVER_CN = "mqtt-broker"

Write-Host "=== 1/4  CA private key + sertifika ===" -ForegroundColor Cyan
openssl genrsa -out ca.key 2048
openssl req -new -x509 -days $DAYS_CA -key ca.key -out ca.crt `
    -subj "/C=$COUNTRY/O=$ORG/CN=$CA_CN"

Write-Host "=== 2/4  Server private key + CSR ===" -ForegroundColor Cyan
openssl genrsa -out server.key 2048
openssl req -new -key server.key -out server.csr `
    -subj "/C=$COUNTRY/O=$ORG/CN=$SERVER_CN"

Write-Host "=== 3/4  CA ile server sertifikasini imzala ===" -ForegroundColor Cyan
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key `
    -CAcreateserial -out server.crt -days $DAYS_SERVER

Remove-Item -ErrorAction SilentlyContinue server.csr, ca.srl

Write-Host "=== 4/4  Mosquitto kullanici/sifre dosyasi ===" -ForegroundColor Cyan
$mosquittoPasswd = Get-Command mosquitto_passwd -ErrorAction SilentlyContinue
if ($mosquittoPasswd) {
    mosquitto_passwd -c -b passwd esp32 esp32_secure_pass
    mosquitto_passwd -b passwd python_client python_secure_pass
    Write-Host "passwd dosyasi olusturuldu (esp32 + python_client)"
} else {
    Write-Host "UYARI: mosquitto_passwd bulunamadi." -ForegroundColor Yellow
    Write-Host "  Mosquitto kurulduktan sonra su komutlari calistirin:"
    Write-Host "    mosquitto_passwd -c -b passwd esp32 esp32_secure_pass"
    Write-Host "    mosquitto_passwd -b passwd python_client python_secure_pass"
}

Write-Host ""
Write-Host "=== Olusturulan dosyalar ===" -ForegroundColor Green
Get-ChildItem ca.*, server.*, passwd -ErrorAction SilentlyContinue | Format-Table Name, Length, LastWriteTime
Write-Host "ca.crt  -> ESP32'ye gomulecek + Python client'a verilecek"
Write-Host "server.* -> Mosquitto broker icin"
Write-Host "passwd   -> Mosquitto kullanici dogrulamasi icin"
