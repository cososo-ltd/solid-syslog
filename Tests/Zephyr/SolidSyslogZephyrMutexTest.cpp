#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogMutex.h"
#include "SolidSyslogMutexDefinition.h"
#include "SolidSyslogMutexErrors.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrMutexErrors.h"
#include "ZephyrMutexFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrMutex)
{
    struct SolidSyslogMutex* mutex = nullptr;

    void setup() override
    {
        ZephyrMutexFake_Reset();
        mutex = SolidSyslogZephyrMutex_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrMutex_Destroy(mutex);
    }
};

// clang-format on

TEST(SolidSyslogZephyrMutex, CreateInitialisesAKernelMutexOnce)
{
    CALLED_FAKE(ZephyrMutexFake_Init, ONCE);
}
