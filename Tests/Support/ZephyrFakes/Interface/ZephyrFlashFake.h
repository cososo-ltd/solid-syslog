#ifndef ZEPHYRFLASHFAKE_H
#define ZEPHYRFLASHFAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    enum
    {
        /** The one partition the flash map holds. */
        ZEPHYR_FLASH_FAKE_PARTITION_ID = 3,
        ZEPHYR_FLASH_FAKE_DEVICE_BYTES = 32768,
        ZEPHYR_FLASH_FAKE_PAGE_BYTES = 256,
        /** Where the partition starts on the device, and how long it is,
         *  until a test says otherwise. */
        ZEPHYR_FLASH_FAKE_PARTITION_OFFSET = 1024,
        ZEPHYR_FLASH_FAKE_PARTITION_BYTES = 2048
    };

    /** A stand-in for Zephyr's flash map over one NOR flash device, holding
     *  one partition. The device is erased, to 0xFF, and ready; it takes a
     *  write of any length at any offset, and needs an erase. As Zephyr does,
     *  a read, a write or an erase that leaves the partition answers -EINVAL,
     *  and an open answers -ENOENT for a partition that is not there and
     *  -ENODEV for one whose device is not ready. A write
     *  clears bits, as a NOR flash does. Each Set...Result gives the answer of
     *  every later call of that function; zero is success. */
    void ZephyrFlashFake_Reset(void);

    /** The whole device's content, from its first byte. */
    uint8_t* ZephyrFlashFake_DeviceBytes(void);

    void ZephyrFlashFake_SetPartition(size_t offset, size_t size);
    /** The pages are laid end to end from the start of the device, as many
     *  as it takes to reach its end. */
    void ZephyrFlashFake_SetPageSize(size_t pageIndex, size_t size);
    /** Every page from @p pageIndex on is @p size bytes. */
    void ZephyrFlashFake_SetPageSizeFrom(size_t pageIndex, size_t size);
    void ZephyrFlashFake_SetDeviceReady(bool ready);
    void ZephyrFlashFake_SetErasedValue(uint8_t value);
    /** Whether an erased byte reads back as the erased value. It does, until
     *  a test says otherwise. */
    void ZephyrFlashFake_SetErasedValueReadable(bool isReadable);
    void ZephyrFlashFake_SetWriteBlockSize(size_t size);
    void ZephyrFlashFake_SetExplicitErase(bool isExplicit);

    unsigned ZephyrFlashFake_OpenCallCount(void);
    unsigned ZephyrFlashFake_CloseCallCount(void);
    void ZephyrFlashFake_SetOpenResult(int result);

    unsigned ZephyrFlashFake_ReadCallCount(void);
    void ZephyrFlashFake_SetReadResult(int result);

    unsigned ZephyrFlashFake_WriteCallCount(void);
    void ZephyrFlashFake_SetWriteResult(int result);

    unsigned ZephyrFlashFake_EraseCallCount(void);
    /** Where in the partition the last erase started, and how long it was. */
    size_t ZephyrFlashFake_LastEraseOffset(void);
    size_t ZephyrFlashFake_LastEraseSize(void);
    void ZephyrFlashFake_SetEraseResult(int result);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRFLASHFAKE_H */
