#include "ZephyrPsaFake.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <psa/crypto.h>

static unsigned psaFakeMacComputeCount;
static psa_key_id_t psaFakeMacComputeKey;
static psa_algorithm_t psaFakeMacComputeAlgorithm;
static const uint8_t* psaFakeMacComputeInput;
static size_t psaFakeMacComputeInputLength;
static const uint8_t* psaFakeMacComputeMac;
static size_t psaFakeMacComputeMacSize;
static psa_status_t psaFakeMacComputeResult;
static unsigned psaFakeMacVerifyCount;
static psa_key_id_t psaFakeMacVerifyKey;
static psa_algorithm_t psaFakeMacVerifyAlgorithm;
static const uint8_t* psaFakeMacVerifyInput;
static size_t psaFakeMacVerifyInputLength;
static const uint8_t* psaFakeMacVerifyMac;
static size_t psaFakeMacVerifyMacLength;
static psa_status_t psaFakeMacVerifyResult;
static unsigned psaFakeGenerateRandomCount;
static const uint8_t* psaFakeGenerateRandomOutput;
static size_t psaFakeGenerateRandomSize;
static psa_status_t psaFakeGenerateRandomResult;
static unsigned psaFakeHashComputeCount;
static psa_algorithm_t psaFakeHashComputeAlgorithm;
static const uint8_t* psaFakeHashComputeInput;
static size_t psaFakeHashComputeInputLength;
static psa_status_t psaFakeHashComputeResult;
static unsigned psaFakeAeadEncryptCount;
static struct ZephyrPsaFakeAeadCall psaFakeAeadEncrypt;
static psa_status_t psaFakeAeadEncryptResult;
static unsigned psaFakeAeadDecryptCount;
static struct ZephyrPsaFakeAeadCall psaFakeAeadDecrypt;
static psa_status_t psaFakeAeadDecryptResult;

static void KeepAeadCall(
    struct ZephyrPsaFakeAeadCall* call,
    psa_key_id_t key,
    psa_algorithm_t alg,
    const uint8_t* nonce,
    size_t nonceLength,
    const uint8_t* input,
    size_t inputLength,
    const uint8_t* output,
    size_t outputSize
);
static size_t Fewer(size_t count, size_t limit);
static bool Overlap(const uint8_t* first, size_t firstCount, const uint8_t* second, size_t secondCount);

void ZephyrPsaFake_Reset(void)
{
    psaFakeMacComputeCount = 0;
    psaFakeMacComputeKey = 0;
    psaFakeMacComputeAlgorithm = 0;
    psaFakeMacComputeInput = NULL;
    psaFakeMacComputeInputLength = 0;
    psaFakeMacComputeMac = NULL;
    psaFakeMacComputeMacSize = 0;
    psaFakeMacComputeResult = PSA_SUCCESS;
    psaFakeMacVerifyCount = 0;
    psaFakeMacVerifyKey = 0;
    psaFakeMacVerifyAlgorithm = 0;
    psaFakeMacVerifyInput = NULL;
    psaFakeMacVerifyInputLength = 0;
    psaFakeMacVerifyMac = NULL;
    psaFakeMacVerifyMacLength = 0;
    psaFakeMacVerifyResult = PSA_SUCCESS;
    psaFakeGenerateRandomCount = 0;
    psaFakeGenerateRandomOutput = NULL;
    psaFakeGenerateRandomSize = 0;
    psaFakeGenerateRandomResult = PSA_SUCCESS;
    psaFakeHashComputeCount = 0;
    psaFakeHashComputeAlgorithm = 0;
    psaFakeHashComputeInput = NULL;
    psaFakeHashComputeInputLength = 0;
    psaFakeHashComputeResult = PSA_SUCCESS;
    psaFakeAeadEncryptCount = 0;
    (void) memset(&psaFakeAeadEncrypt, 0, sizeof psaFakeAeadEncrypt);
    psaFakeAeadEncryptResult = PSA_SUCCESS;
    psaFakeAeadDecryptCount = 0;
    (void) memset(&psaFakeAeadDecrypt, 0, sizeof psaFakeAeadDecrypt);
    psaFakeAeadDecryptResult = PSA_SUCCESS;
}

unsigned ZephyrPsaFake_MacComputeCallCount(void)
{
    return psaFakeMacComputeCount;
}

uint32_t ZephyrPsaFake_LastMacComputeKey(void)
{
    return psaFakeMacComputeKey;
}

uint32_t ZephyrPsaFake_LastMacComputeAlgorithm(void)
{
    return psaFakeMacComputeAlgorithm;
}

const uint8_t* ZephyrPsaFake_LastMacComputeInput(void)
{
    return psaFakeMacComputeInput;
}

size_t ZephyrPsaFake_LastMacComputeInputLength(void)
{
    return psaFakeMacComputeInputLength;
}

const uint8_t* ZephyrPsaFake_LastMacComputeMac(void)
{
    return psaFakeMacComputeMac;
}

size_t ZephyrPsaFake_LastMacComputeMacSize(void)
{
    return psaFakeMacComputeMacSize;
}

void ZephyrPsaFake_SetMacComputeResult(int32_t status)
{
    psaFakeMacComputeResult = status;
}

unsigned ZephyrPsaFake_MacVerifyCallCount(void)
{
    return psaFakeMacVerifyCount;
}

uint32_t ZephyrPsaFake_LastMacVerifyKey(void)
{
    return psaFakeMacVerifyKey;
}

uint32_t ZephyrPsaFake_LastMacVerifyAlgorithm(void)
{
    return psaFakeMacVerifyAlgorithm;
}

const uint8_t* ZephyrPsaFake_LastMacVerifyInput(void)
{
    return psaFakeMacVerifyInput;
}

size_t ZephyrPsaFake_LastMacVerifyInputLength(void)
{
    return psaFakeMacVerifyInputLength;
}

const uint8_t* ZephyrPsaFake_LastMacVerifyMac(void)
{
    return psaFakeMacVerifyMac;
}

size_t ZephyrPsaFake_LastMacVerifyMacLength(void)
{
    return psaFakeMacVerifyMacLength;
}

void ZephyrPsaFake_SetMacVerifyResult(int32_t status)
{
    psaFakeMacVerifyResult = status;
}

psa_status_t psa_mac_compute(
    psa_key_id_t key,
    psa_algorithm_t alg,
    const uint8_t* input,
    size_t input_length,
    uint8_t* mac,
    size_t mac_size,
    size_t* mac_length
)
{
    psaFakeMacComputeCount++;
    psaFakeMacComputeKey = key;
    psaFakeMacComputeAlgorithm = alg;
    psaFakeMacComputeInput = input;
    psaFakeMacComputeInputLength = input_length;
    psaFakeMacComputeMac = mac;
    psaFakeMacComputeMacSize = mac_size;
    if (psaFakeMacComputeResult == PSA_SUCCESS)
    {
        (void) memset(mac, ZEPHYR_PSA_FAKE_MAC_BYTE, mac_size);
        *mac_length = mac_size;
    }
    return psaFakeMacComputeResult;
}

psa_status_t psa_mac_verify(
    psa_key_id_t key,
    psa_algorithm_t alg,
    const uint8_t* input,
    size_t input_length,
    const uint8_t* mac,
    size_t mac_length
)
{
    psaFakeMacVerifyCount++;
    psaFakeMacVerifyKey = key;
    psaFakeMacVerifyAlgorithm = alg;
    psaFakeMacVerifyInput = input;
    psaFakeMacVerifyInputLength = input_length;
    psaFakeMacVerifyMac = mac;
    psaFakeMacVerifyMacLength = mac_length;
    return psaFakeMacVerifyResult;
}

unsigned ZephyrPsaFake_GenerateRandomCallCount(void)
{
    return psaFakeGenerateRandomCount;
}

const uint8_t* ZephyrPsaFake_LastGenerateRandomOutput(void)
{
    return psaFakeGenerateRandomOutput;
}

size_t ZephyrPsaFake_LastGenerateRandomSize(void)
{
    return psaFakeGenerateRandomSize;
}

void ZephyrPsaFake_SetGenerateRandomResult(int32_t status)
{
    psaFakeGenerateRandomResult = status;
}

unsigned ZephyrPsaFake_AeadEncryptCallCount(void)
{
    return psaFakeAeadEncryptCount;
}

const struct ZephyrPsaFakeAeadCall* ZephyrPsaFake_LastAeadEncrypt(void)
{
    return &psaFakeAeadEncrypt;
}

void ZephyrPsaFake_SetAeadEncryptResult(int32_t status)
{
    psaFakeAeadEncryptResult = status;
}

unsigned ZephyrPsaFake_AeadDecryptCallCount(void)
{
    return psaFakeAeadDecryptCount;
}

const struct ZephyrPsaFakeAeadCall* ZephyrPsaFake_LastAeadDecrypt(void)
{
    return &psaFakeAeadDecrypt;
}

void ZephyrPsaFake_SetAeadDecryptResult(int32_t status)
{
    psaFakeAeadDecryptResult = status;
}

psa_status_t psa_generate_random(uint8_t* output, size_t output_size)
{
    psaFakeGenerateRandomCount++;
    psaFakeGenerateRandomOutput = output;
    psaFakeGenerateRandomSize = output_size;
    if (psaFakeGenerateRandomResult == PSA_SUCCESS)
    {
        (void) memset(output, ZEPHYR_PSA_FAKE_RANDOM_BYTE, output_size);
    }
    return psaFakeGenerateRandomResult;
}

unsigned ZephyrPsaFake_HashComputeCallCount(void)
{
    return psaFakeHashComputeCount;
}

uint32_t ZephyrPsaFake_LastHashComputeAlgorithm(void)
{
    return psaFakeHashComputeAlgorithm;
}

const uint8_t* ZephyrPsaFake_LastHashComputeInput(void)
{
    return psaFakeHashComputeInput;
}

size_t ZephyrPsaFake_LastHashComputeInputLength(void)
{
    return psaFakeHashComputeInputLength;
}

void ZephyrPsaFake_SetHashComputeResult(int32_t status)
{
    psaFakeHashComputeResult = status;
}

psa_status_t psa_hash_compute(
    psa_algorithm_t alg,
    const uint8_t* input,
    size_t input_length,
    uint8_t* hash,
    size_t hash_size,
    size_t* hash_length
)
{
    enum
    {
        SHA1_BYTES = 20,
        SHA256_BYTES = 32
    };

    size_t length = (alg == PSA_ALG_SHA_1) ? (size_t) SHA1_BYTES : (size_t) SHA256_BYTES;
    psa_status_t status = psaFakeHashComputeResult;
    psaFakeHashComputeCount++;
    psaFakeHashComputeAlgorithm = alg;
    psaFakeHashComputeInput = input;
    psaFakeHashComputeInputLength = input_length;
    if ((status == PSA_SUCCESS) && (hash_size < length))
    {
        status = PSA_ERROR_BUFFER_TOO_SMALL;
    }
    if (status == PSA_SUCCESS)
    {
        (void) memset(hash, ZEPHYR_PSA_FAKE_HASH_BYTE, length);
        *hash_length = length;
    }
    return status;
}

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
)
{
    psaFakeAeadEncryptCount++;
    KeepAeadCall(
        &psaFakeAeadEncrypt,
        key,
        alg,
        nonce,
        nonce_length,
        plaintext,
        plaintext_length,
        ciphertext,
        ciphertext_size
    );
    psaFakeAeadEncrypt.AdditionalData = additional_data;
    psaFakeAeadEncrypt.AdditionalDataLength = additional_data_length;
    psa_status_t status = psaFakeAeadEncryptResult;
    if ((status == PSA_SUCCESS) && (ciphertext_size < (plaintext_length + ZEPHYR_PSA_FAKE_TAG_BYTES)))
    {
        status = PSA_ERROR_BUFFER_TOO_SMALL;
    }
    if (status == PSA_SUCCESS)
    {
        for (size_t index = 0; index < plaintext_length; index++)
        {
            ciphertext[index] = (uint8_t) (plaintext[index] ^ ZEPHYR_PSA_FAKE_CIPHER_MASK);
        }
        (void) memset(&ciphertext[plaintext_length], ZEPHYR_PSA_FAKE_TAG_BYTE, ZEPHYR_PSA_FAKE_TAG_BYTES);
        *ciphertext_length = plaintext_length + ZEPHYR_PSA_FAKE_TAG_BYTES;
    }
    return status;
}

static void KeepAeadCall(
    struct ZephyrPsaFakeAeadCall* call,
    psa_key_id_t key,
    psa_algorithm_t alg,
    const uint8_t* nonce,
    size_t nonceLength,
    const uint8_t* input,
    size_t inputLength,
    const uint8_t* output,
    size_t outputSize
)
{
    call->Key = key;
    call->Algorithm = alg;
    (void) memcpy(call->Nonce, nonce, Fewer(nonceLength, sizeof call->Nonce));
    call->NonceLength = nonceLength;
    (void) memcpy(call->Input, input, Fewer(inputLength, sizeof call->Input));
    call->InputLength = inputLength;
    call->Output = output;
    call->OutputSize = outputSize;
    call->InputAndOutputOverlap = Overlap(input, inputLength, output, outputSize);
}

static size_t Fewer(size_t count, size_t limit)
{
    return (count < limit) ? count : limit;
}

static bool Overlap(const uint8_t* first, size_t firstCount, const uint8_t* second, size_t secondCount)
{
    uintptr_t firstStart = (uintptr_t) first;
    uintptr_t secondStart = (uintptr_t) second;
    return (firstStart < (secondStart + secondCount)) && (secondStart < (firstStart + firstCount));
}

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
)
{
    psaFakeAeadDecryptCount++;
    KeepAeadCall(
        &psaFakeAeadDecrypt,
        key,
        alg,
        nonce,
        nonce_length,
        ciphertext,
        ciphertext_length,
        plaintext,
        plaintext_size
    );
    psaFakeAeadDecrypt.AdditionalData = additional_data;
    psaFakeAeadDecrypt.AdditionalDataLength = additional_data_length;
    if (psaFakeAeadDecryptResult == PSA_SUCCESS)
    {
        size_t count = ciphertext_length - ZEPHYR_PSA_FAKE_TAG_BYTES;
        for (size_t index = 0; index < count; index++)
        {
            plaintext[index] = (uint8_t) (ciphertext[index] ^ ZEPHYR_PSA_FAKE_CIPHER_MASK);
        }
        *plaintext_length = count;
    }
    return psaFakeAeadDecryptResult;
}
