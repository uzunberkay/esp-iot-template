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

esp_err_t crypto_init(const char *passphrase);
bool crypto_is_enabled(void);
esp_err_t crypto_encrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len);
esp_err_t crypto_decrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len);

#endif /* CRYPTO_UTILS_H */
