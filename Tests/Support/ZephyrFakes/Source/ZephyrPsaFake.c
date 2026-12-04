#include "ZephyrPsaFake.h"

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
