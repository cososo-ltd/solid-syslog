#ifndef ZEPHYRPSAFAKE_H
#define ZEPHYRPSAFAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

enum
{
    ZEPHYR_PSA_FAKE_MAC_BYTE = 0xA5,
    ZEPHYR_PSA_FAKE_RANDOM_BYTE = 0xC0,
    ZEPHYR_PSA_FAKE_HASH_BYTE = 0x5C,
    ZEPHYR_PSA_FAKE_CIPHER_MASK = 0xFF,
    ZEPHYR_PSA_FAKE_TAG_BYTE = 0x7A,
    ZEPHYR_PSA_FAKE_TAG_BYTES = 16,
    ZEPHYR_PSA_FAKE_AEAD_NONCE_BYTES = 16,
    ZEPHYR_PSA_FAKE_AEAD_INPUT_BYTES = 64
};

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** A stand-in for PSA Crypto. Each Set...Result gives the status of every
     *  later call of that function; zero is PSA_SUCCESS. */
    void ZephyrPsaFake_Reset(void);

    /** psa_mac_compute fills the MAC it is given room for with
     *  ZEPHYR_PSA_FAKE_MAC_BYTE. */
    unsigned ZephyrPsaFake_MacComputeCallCount(void);
    uint32_t ZephyrPsaFake_LastMacComputeKey(void);
    uint32_t ZephyrPsaFake_LastMacComputeAlgorithm(void);
    const uint8_t* ZephyrPsaFake_LastMacComputeInput(void);
    size_t ZephyrPsaFake_LastMacComputeInputLength(void);
    const uint8_t* ZephyrPsaFake_LastMacComputeMac(void);
    size_t ZephyrPsaFake_LastMacComputeMacSize(void);
    void ZephyrPsaFake_SetMacComputeResult(int32_t status);

    unsigned ZephyrPsaFake_MacVerifyCallCount(void);
    uint32_t ZephyrPsaFake_LastMacVerifyKey(void);
    uint32_t ZephyrPsaFake_LastMacVerifyAlgorithm(void);
    const uint8_t* ZephyrPsaFake_LastMacVerifyInput(void);
    size_t ZephyrPsaFake_LastMacVerifyInputLength(void);
    const uint8_t* ZephyrPsaFake_LastMacVerifyMac(void);
    size_t ZephyrPsaFake_LastMacVerifyMacLength(void);
    void ZephyrPsaFake_SetMacVerifyResult(int32_t status);

    /** psa_generate_random fills its output with ZEPHYR_PSA_FAKE_RANDOM_BYTE. */
    unsigned ZephyrPsaFake_GenerateRandomCallCount(void);
    const uint8_t* ZephyrPsaFake_LastGenerateRandomOutput(void);
    size_t ZephyrPsaFake_LastGenerateRandomSize(void);
    void ZephyrPsaFake_SetGenerateRandomResult(int32_t status);

    /** psa_hash_compute fills the hash with ZEPHYR_PSA_FAKE_HASH_BYTE, to the
     *  length of the algorithm asked for. */
    unsigned ZephyrPsaFake_HashComputeCallCount(void);
    uint32_t ZephyrPsaFake_LastHashComputeAlgorithm(void);
    const uint8_t* ZephyrPsaFake_LastHashComputeInput(void);
    size_t ZephyrPsaFake_LastHashComputeInputLength(void);
    void ZephyrPsaFake_SetHashComputeResult(int32_t status);

    /** What one AEAD call was given. The nonce and the input are copies, taken
     *  before the output is written. */
    struct ZephyrPsaFakeAeadCall
    {
        uint32_t Key;
        uint32_t Algorithm;
        uint8_t Nonce[ZEPHYR_PSA_FAKE_AEAD_NONCE_BYTES];
        size_t NonceLength;
        const uint8_t* AdditionalData;
        size_t AdditionalDataLength;
        uint8_t Input[ZEPHYR_PSA_FAKE_AEAD_INPUT_BYTES];
        size_t InputLength;
        const uint8_t* Output;
        size_t OutputSize;
        bool InputAndOutputOverlap;
    };

    /** psa_aead_encrypt answers each plaintext byte exclusive-or
     *  ZEPHYR_PSA_FAKE_CIPHER_MASK, then a tag of ZEPHYR_PSA_FAKE_TAG_BYTE, and
     *  PSA_ERROR_BUFFER_TOO_SMALL where the two do not fit the output. */
    unsigned ZephyrPsaFake_AeadEncryptCallCount(void);
    const struct ZephyrPsaFakeAeadCall* ZephyrPsaFake_LastAeadEncrypt(void);
    void ZephyrPsaFake_SetAeadEncryptResult(int32_t status);

    /** psa_aead_decrypt answers each ciphertext byte before the tag
     *  exclusive-or ZEPHYR_PSA_FAKE_CIPHER_MASK. */
    unsigned ZephyrPsaFake_AeadDecryptCallCount(void);
    const struct ZephyrPsaFakeAeadCall* ZephyrPsaFake_LastAeadDecrypt(void);
    void ZephyrPsaFake_SetAeadDecryptResult(int32_t status);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRPSAFAKE_H */
