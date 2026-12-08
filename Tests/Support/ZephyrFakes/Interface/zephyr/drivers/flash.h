/* A test stand-in for Zephyr's <zephyr/drivers/flash.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_DRIVERS_FLASH_H_
#define ZEPHYR_FAKES_ZEPHYR_DRIVERS_FLASH_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include <zephyr/device.h>

#ifdef __cplusplus
extern "C"
{
#endif

    struct flash_parameters
    {
        size_t write_block_size;

        struct
        {
            bool no_explicit_erase;
        } caps;

        uint8_t erase_value;
    };

    enum
    {
        FLASH_ERASE_C_EXPLICIT = 0x01
    };

    struct flash_pages_info
    {
        off_t start_offset;
        size_t size;
        uint32_t index;
    };

    typedef bool (*flash_page_cb)(const struct flash_pages_info* info, void* data);

    const struct flash_parameters* flash_get_parameters(const struct device* dev);
    int flash_params_get_erase_cap(const struct flash_parameters* p);
    void flash_page_foreach(const struct device* dev, flash_page_cb cb, void* data);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_DRIVERS_FLASH_H_ */
