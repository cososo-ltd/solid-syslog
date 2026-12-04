#ifndef ZEPHYRPSAFAKE_H
#define ZEPHYRPSAFAKE_H

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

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

SOLIDSYSLOG_EXTERN_C_END

enum
{
    ZEPHYR_PSA_FAKE_MAC_BYTE = 0xA5
};

#endif /* ZEPHYRPSAFAKE_H */
