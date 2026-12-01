#include "SolidSyslogAtomicCounterTestHelper.h"

#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/atomic.h>

#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrAtomicCounterPrivate.h"

struct SolidSyslogAtomicCounter* TestAtomicCounter_Create(void)
{
    return SolidSyslogZephyrAtomicCounter_Create();
}

void TestAtomicCounter_Init(struct SolidSyslogAtomicCounter* base, uint32_t value)
{
    struct SolidSyslogZephyrAtomicCounter* self = (struct SolidSyslogZephyrAtomicCounter*) base;
    (void) atomic_set(&self->Value, (atomic_val_t) value);
}

uint32_t TestAtomicCounter_Increment(struct SolidSyslogAtomicCounter* base)
{
    return SolidSyslogAtomicCounter_Increment(base);
}

void TestAtomicCounter_Destroy(struct SolidSyslogAtomicCounter* base)
{
    SolidSyslogZephyrAtomicCounter_Destroy(base);
}

size_t TestAtomicCounter_PoolSize(void)
{
    return SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE;
}
