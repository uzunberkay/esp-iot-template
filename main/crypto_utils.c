/**
 * @file crypto_utils.c
 * @brief AES-128-GCM sifreleme modulu implementasyonu.
 *
 * mbedtls GCM API'si kullanarak mesaj sifreleme/cozme islemleri yapar.
 * Her sifreleme isleminde rastgele IV uretilir (replay koruması).
 */

#include "crypto_utils.h"

#include <string.h>

#include "esp_log.h"
#include "esp_random.h"
#include "mbedtls/gcm.h"
#include "mbedtls/sha256.h"

static const char *TAG = "CRYPTO";

static uint8_t s_key[16];
static bool s_initialized = false;

esp_err_t crypto_init(const char *passphrase)
{
    if (passphrase == NULL || passphrase[0] == '\0') {
        ESP_LOGW(TAG, "Sifreleme anahtari bos, sifreleme devre disi.");
        s_initialized = false;
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t hash[32];
    mbedtls_sha256((const uint8_t *)passphrase, strlen(passphrase), hash, 0);
    memcpy(s_key, hash, sizeof(s_key));

    s_initialized = true;
    ESP_LOGI(TAG, "AES-128-GCM sifreleme aktif.");
    return ESP_OK;
}

bool crypto_is_enabled(void)
{
    return s_initialized;
}

esp_err_t crypto_encrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len)
{
    if (!s_initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t *iv         = output;
    uint8_t *ciphertext = output + CRYPTO_IV_SIZE;
    uint8_t *tag_dst    = output + CRYPTO_IV_SIZE + input_len;

    esp_fill_random(iv, CRYPTO_IV_SIZE);

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);

    int ret = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, s_key, 128);
    if (ret != 0) {
        ESP_LOGE(TAG, "gcm_setkey hatasi: -0x%04x", (unsigned)-ret);
        mbedtls_gcm_free(&gcm);
        return ESP_FAIL;
    }

    ret = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT,
                                     input_len,
                                     iv, CRYPTO_IV_SIZE,
                                     NULL, 0,
                                     input, ciphertext,
                                     CRYPTO_TAG_SIZE, tag_dst);
    mbedtls_gcm_free(&gcm);

    if (ret != 0) {
        ESP_LOGE(TAG, "Sifreleme hatasi: -0x%04x", (unsigned)-ret);
        return ESP_FAIL;
    }

    *output_len = CRYPTO_IV_SIZE + input_len + CRYPTO_TAG_SIZE;
    return ESP_OK;
}

esp_err_t crypto_decrypt(const uint8_t *input, size_t input_len,
                         uint8_t *output, size_t *output_len)
{
    if (!s_initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (input_len <= CRYPTO_OVERHEAD) {
        ESP_LOGE(TAG, "Sifreli veri cok kisa (%d byte)", (int)input_len);
        return ESP_ERR_INVALID_SIZE;
    }

    size_t data_len         = input_len - CRYPTO_OVERHEAD;
    const uint8_t *iv       = input;
    const uint8_t *cipher   = input + CRYPTO_IV_SIZE;
    const uint8_t *tag_src  = input + CRYPTO_IV_SIZE + data_len;

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);

    int ret = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, s_key, 128);
    if (ret != 0) {
        mbedtls_gcm_free(&gcm);
        return ESP_FAIL;
    }

    ret = mbedtls_gcm_auth_decrypt(&gcm, data_len,
                                    iv, CRYPTO_IV_SIZE,
                                    NULL, 0,
                                    tag_src, CRYPTO_TAG_SIZE,
                                    cipher, output);
    mbedtls_gcm_free(&gcm);

    if (ret != 0) {
        ESP_LOGE(TAG, "Cozme/dogrulama hatasi: -0x%04x (sahte mesaj?)",
                 (unsigned)-ret);
        return ESP_FAIL;
    }

    *output_len = data_len;
    return ESP_OK;
}
