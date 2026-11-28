#include "fs.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "хэрэглээ: %s disk.img /name\n", argv[0]);
        return 1;
    }
    const char *name = path_to_name(argv[2]);
    if (name == NULL) {
        fprintf(stderr, "%s: буруу зам\n", argv[2]);
        return 1;
    }

    struct fs fs;
    if (fs_open(&fs, argv[1]) < 0)
        return 1;

    int status = 1;
    uint32_t inum = dir_remove(&fs, name);
    if (inum == 0) {
        fprintf(stderr, "/%s: файл олдсонгүй\n", name);
        goto out;
    }

    struct inode ino;
    if (inode_read(&fs, inum, &ino) < 0)
        goto out;
    inode_truncate(&fs, &ino);
    inode_free(&fs, inum);
    status = 0;

out:
    fs_close(&fs);
    return status;
}
