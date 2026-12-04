#include "CppUTest/TestHarness.h"

#include "SolidSyslogFormatter.h"
#include "SolidSyslogHeaderFieldPrivate.h"
#include "SolidSyslogZephyrHostname.h"
#include "ZephyrHostnameFake.h"

enum
{
    FORMATTER_BUFFER_SIZE = 256
};

// clang-format off
TEST_GROUP(SolidSyslogZephyrHostname)
{
    SolidSyslogFormatterStorage storage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(FORMATTER_BUFFER_SIZE)];
    struct SolidSyslogFormatter* formatter = nullptr;
    struct SolidSyslogHeaderField field{};

    void setup() override
    {
        formatter = SolidSyslogFormatter_Create(storage, FORMATTER_BUFFER_SIZE);
        SolidSyslogHeaderField_FromFormatter(&field, formatter, FORMATTER_BUFFER_SIZE);
    }

    [[nodiscard]] const char* formatted() const
    {
        return SolidSyslogFormatter_AsFormattedBuffer(formatter);
    }
};

// clang-format on

TEST(SolidSyslogZephyrHostname, WritesTheNameZephyrAnswers)
{
    ZephyrHostnameFake_SetHostname("zephyr-node");

    SolidSyslogZephyr_GetHostname(&field, nullptr);

    STRCMP_EQUAL("zephyr-node", formatted());
}
