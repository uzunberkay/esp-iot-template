/**
 * @file crypto_utils.h
 * @brief AES-128-GCM tabanli uygulama seviyesi sifreleme modulu.
 *
 * MQTT mesajlarini gondermeden once sifreler, alirken cozer.
 * TLS (transport sifreleme) uzerine ek bir katman olarak calisir.
 *
 * Sifreli mesaj formati:
 *   [12 byte IV/nonce][N byte ciphertext][16 byte GCM auth tag]
 */

#ifndef CRYPTO_UTILS_H
#define CRYPTO_UTILS_H

#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/** @brief IV (Initialization Vector) boyutu. */
#define CRYPTO_IV_SIZE  12

/** @brief GCM authentication tag boyutu. */
#define CRYPTO_TAG_SIZE 16

/** @brief Her sifreli mesaja eklenen toplam overhead (IV + tag). */
#define CRYPTO_OVERHEAD (CRYPTO_IV_SIZE + CRYPTO_TAG_SIZE)

/**
 * @brief Sifreleme modulunu baslatir.
 *
 * Verilen parola SHA-256 ile hash'lenerek 128-bit AES anahtari turetilir.
 *
 * @param[in] passphrase Sifreleme parolasi (bos ise sifreleme devre disi).
 *
 * @return
 *      - ESP_OK:              Baslatildi.
 *      - ESP_ERR_INVALID_ARG: Parola bos/NULL (sifreleme devre disi).
 */
esp_err_t crypto_init(const char *passphrase);

/**
 * @brief Sifreleme modulunun aktif olup olmadigini dondurur.
 *
 * @return true ise sifreleme aktif, false ise devre disi.
 */
bool crypto_is_enabled(void);

/**
 * @brief Plaintext veriyi AES-128-GCM ile sifreler.
 *
 * Cikti formati: [12B IV][ciphertext][16B tag]
 * @p output buffer'i en az (input_len + CRYPTO_OVERHEAD) boyutunda olmalidir.
 *
 * @param[in]  input      Sifrelenmemis veri.
 * @param[in]  input_len  Veri uzunlugu.
 * @param[out] output     Sifreli cikti buffer'i.
 * @param[out] output_len Sifreli cikti uzunlugu.
 *
 * @return
 *      - ESP_OK:                Basarili.
 *      - ESP_ERR_INVALID_STATE: Modul baslatilmamis.
 *      - ESP_FAIL:              Sifreleme hatasi.
 */
esp_err_t crypto_encrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len);

/**
 * @brief AES-128-GCM ile sifreli veriyi cozer.
 *
 * Girdi formati: [12B IV][ciphertext][16B tag]
 * @p output buffer'i en az (input_len - CRYPTO_OVERHEAD) boyutunda olmalidir.
 *
 * @param[in]  input      Sifreli veri.
 * @param[in]  input_len  Sifreli veri uzunlugu.
 * @param[out] output     Cozulmus cikti buffer'i.
 * @param[out] output_len Cozulmus cikti uzunlugu.
 *
 * @return
 *      - ESP_OK:               Basarili (auth tag dogrulandi).
 *      - ESP_ERR_INVALID_STATE: Modul baslatilmamis.
 *      - ESP_ERR_INVALID_SIZE:  Girdi cok kisa.
 *      - ESP_FAIL:              Cozme/dogrulama hatasi (sahte mesaj?).
 */
esp_err_t crypto_decrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len);

#endif /* CRYPTO_UTILS_H */
