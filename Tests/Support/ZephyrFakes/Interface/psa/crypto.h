/* A stand-in for the part of PSA Crypto's <psa/crypto.h> that the Zephyr
 * adapters call. The values are those of the PSA Certified Crypto API. */
#ifndef ZEPHYRFAKES_PSA_CRYPTO_H
#define ZEPHYRFAKES_PSA_CRYPTO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef int32_t psa_status_t;
    typedef uint32_t psa_key_id_t;
    typedef uint32_t psa_algorithm_t;

#define PSA_SUCCESS ((psa_status_t) 0)
#define PSA_ERROR_NOT_SUPPORTED ((psa_status_t) - 134)
#define PSA_ERROR_GENERIC_ERROR ((psa_status_t) - 132)
#define PSA_ERROR_INVALID_HANDLE ((psa_status_t) - 136)
#define PSA_ERROR_BUFFER_TOO_SMALL ((psa_status_t) - 138)
#define PSA_ERROR_INVALID_SIGNATURE ((psa_status_t) - 149)

#define PSA_KEY_ID_NULL ((psa_key_id_t) 0)

#define PSA_ALG_SHA_1 ((psa_algorithm_t) 0x02000005)
#define PSA_ALG_SHA_256 ((psa_algorithm_t) 0x02000009)
#define PSA_ALG_HMAC(hash) ((psa_algorithm_t) (0x03800000U | ((hash) & 0x000000ffU)))
#define PSA_ALG_GCM ((psa_algorithm_t) 0x05500200)

    psa_status_t psa_mac_compute(
        psa_key_id_t key,
        psa_algorithm_t alg,
        const uint8_t* input,
        size_t input_length,
        uint8_t* mac,
        size_t mac_size,
        size_t* mac_length
    );

    psa_status_t psa_mac_verify(
        psa_key_id_t key,
        psa_algorithm_t alg,
        const uint8_t* input,
        size_t input_length,
        const uint8_t* mac,
        size_t mac_length
    );

    psa_status_t psa_generate_random(uint8_t* output, size_t output_size);

    psa_status_t psa_hash_compute(
        psa_algorithm_t alg,
        const uint8_t* input,
        size_t input_length,
        uint8_t* hash,
        size_t hash_size,
        size_t* hash_length
    );

    psa_status_t psa_aead_encrypt(
        psa_key_id_t key,
        psa_algorithm_t alg,
        const uint8_t* nonce,
        size_t nonce_length,
        const uint8_t* additional_data,
        size_t additional_data_length,
        const uint8_t* plaintext,
        size_t plaintext_length,
        uint8_t* ciphertext,
        size_t ciphertext_size,
        size_t* ciphertext_length
    );

    psa_status_t psa_aead_decrypt(
        psa_key_id_t key,
        psa_algorithm_t alg,
        const uint8_t* nonce,
        size_t nonce_length,
        const uint8_t* additional_data,
        size_t additional_data_length,
        const uint8_t* ciphertext,
        size_t ciphertext_length,
        uint8_t* plaintext,
        size_t plaintext_size,
        size_t* plaintext_length
    );

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYRFAKES_PSA_CRYPTO_H */
