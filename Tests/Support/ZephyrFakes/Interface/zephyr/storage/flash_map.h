/* A test stand-in for Zephyr's <zephyr/storage/flash_map.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_STORAGE_FLASH_MAP_H_
#define ZEPHYR_FAKES_ZEPHYR_STORAGE_FLASH_MAP_H_

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include <zephyr/device.h>

/* The devicetree's part: a chosen node is its property's name, and a test
 * build says which partition that is with a definition of
 * ZEPHYR_FAKES_PARTITION_ID_OF_<property>. */
#define DT_CHOSEN(property) property
#define DT_PARTITION_ID(node) ZEPHYR_FAKES_PARTITION_ID_OF(node)
#define ZEPHYR_FAKES_PARTITION_ID_OF(node) ZEPHYR_FAKES_PARTITION_ID_OF_##node

#ifdef __cplusplus
extern "C"
{
#endif

    struct flash_area
    {
        uint8_t fa_id;
        uint16_t pad16;
        off_t fa_off;
        size_t fa_size;
        const struct device* fa_dev;
    };

    int flash_area_open(uint8_t id, const struct flash_area** fa);
    void flash_area_close(const struct flash_area* fa);
    int flash_area_read(const struct flash_area* fa, off_t off, void* dst, size_t len);
    int flash_area_write(const struct flash_area* fa, off_t off, const void* src, size_t len);
    int flash_area_erase(const struct flash_area* fa, off_t off, size_t len);
    uint32_t flash_area_align(const struct flash_area* fa);
    uint8_t flash_area_erased_val(const struct flash_area* fa);
    const struct device* flash_area_get_device(const struct flash_area* fa);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_STORAGE_FLASH_MAP_H_ */
