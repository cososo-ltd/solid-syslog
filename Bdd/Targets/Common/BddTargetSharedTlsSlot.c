#include "BddTargetSharedTlsSlot.h"

#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"

static const uint32_t MTLS_MODE_VERSION_BIT = 0x80000000U;

uint32_t BddTargetSharedTlsSlot_GetStreamVersion(void* context)
{
    uint32_t mode = BddTargetSwitchConfig_IsMtlsMode() ? MTLS_MODE_VERSION_BIT : 0U;
    return BddTargetTlsConfig_GetStreamVersion(context) ^ mode;
}
