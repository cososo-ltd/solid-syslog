#ifndef BDD_TARGET_DISK_H
#define BDD_TARGET_DISK_H

#include <stdbool.h>

/* The Zephyr target's disk on a machine that has none: a file on the machine
 * the emulator runs on, reached by semihosting and offered to Zephyr through
 * its disk-access API under the name below. */
#define BDD_TARGET_DISK_NAME "bdd"

/* Opens the file, making it if it is not there or is too short, and registers
 * the disk. Answers true once the disk is registered, and at once on a later
 * call. A file it had to make reads as zeros, so the filesystem above finds
 * nothing and is formatted on first use. */
bool BddTargetDisk_EnsureRegistered(void);

#endif /* BDD_TARGET_DISK_H */
