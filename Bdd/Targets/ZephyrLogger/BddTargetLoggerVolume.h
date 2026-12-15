#ifndef BDD_TARGET_LOGGER_VOLUME_H
#define BDD_TARGET_LOGGER_VOLUME_H

/* The volume a store in files is kept on, which is the application's to
 * mount: one source file for a build whose store is in files, and one for a
 * build whose store is not. */
void BddTargetLoggerVolume_Mount(void);

#endif /* BDD_TARGET_LOGGER_VOLUME_H */
