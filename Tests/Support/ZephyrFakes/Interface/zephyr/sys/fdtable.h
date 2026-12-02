/* A test stand-in for Zephyr's <zephyr/sys/fdtable.h>.
 *
 * It supplies the names the adapters under Platform/Zephyr/ pass to
 * zsock_fcntl, with Zephyr 4.5's values, and depends on no SolidSyslog header.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_SYS_FDTABLE_H_
#define ZEPHYR_FAKES_ZEPHYR_SYS_FDTABLE_H_

#define ZVFS_O_NONBLOCK 0x4000

#define ZVFS_F_GETFL 3
#define ZVFS_F_SETFL 4

#endif /* ZEPHYR_FAKES_ZEPHYR_SYS_FDTABLE_H_ */
