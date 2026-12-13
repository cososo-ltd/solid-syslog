/* A test stand-in for Zephyr's <zephyr/app_memory/app_memdomain.h>.
 *
 * On the host there is no memory protection to place anything for, so the
 * placement macros expand to nothing, as Zephyr's do with user mode off, and
 * a partition is an object with nothing in it. */
#ifndef ZEPHYR_FAKES_ZEPHYR_APP_MEMORY_APP_MEMDOMAIN_H_
#define ZEPHYR_FAKES_ZEPHYR_APP_MEMORY_APP_MEMDOMAIN_H_

#include <zephyr/kernel.h>

#define K_APP_BMEM(id)
#define K_APP_DMEM(id)
#define K_APPMEM_PARTITION_DEFINE(name) struct k_mem_partition name = {0}

#endif /* ZEPHYR_FAKES_ZEPHYR_APP_MEMORY_APP_MEMDOMAIN_H_ */
