/* A test stand-in for Zephyr's <zephyr/fs/fs.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_FS_FS_H_
#define ZEPHYR_FAKES_ZEPHYR_FS_FS_H_

#include <stddef.h>
#include <stdint.h>

/* Zephyr takes ssize_t and off_t from the C library, and one host compiler
 * has no ssize_t. */
#if defined(_MSC_VER)
#include <sys/types.h>
typedef intptr_t ssize_t;
#else
#include <sys/types.h>
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    enum
    {
        FS_O_READ = 0x01,
        FS_O_WRITE = 0x02,
        FS_O_RDWR = 0x03,
        FS_O_CREATE = 0x10,
        FS_O_APPEND = 0x20,
        FS_O_TRUNC = 0x40
    };

    enum
    {
        FS_SEEK_SET = 0,
        FS_SEEK_CUR = 1,
        FS_SEEK_END = 2
    };

    enum
    {
        MAX_FILE_NAME = 255
    };

    typedef uint8_t fs_mode_t;

    struct fs_mount_t;

    struct fs_file_t
    {
        void* filep;
        const struct fs_mount_t* mp;
        fs_mode_t flags;
    };

    enum fs_dir_entry_type
    {
        FS_DIR_ENTRY_FILE = 0,
        FS_DIR_ENTRY_DIR
    };

    struct fs_dirent
    {
        enum fs_dir_entry_type type;
        char name[MAX_FILE_NAME + 1];
        size_t size;
    };

    static inline void fs_file_t_init(struct fs_file_t * zfp)
    {
        zfp->filep = NULL;
        zfp->mp = NULL;
        zfp->flags = 0;
    }

    int fs_open(struct fs_file_t * zfp, const char* file_name, fs_mode_t flags);
    int fs_close(struct fs_file_t * zfp);
    int fs_unlink(const char* path);
    ssize_t fs_read(struct fs_file_t * zfp, void* ptr, size_t size);
    ssize_t fs_write(struct fs_file_t * zfp, const void* ptr, size_t size);
    int fs_seek(struct fs_file_t * zfp, off_t offset, int whence);
    off_t fs_tell(struct fs_file_t * zfp);
    int fs_truncate(struct fs_file_t * zfp, off_t length);
    int fs_sync(struct fs_file_t * zfp);
    int fs_stat(const char* path, struct fs_dirent* entry);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_FS_FS_H_ */
