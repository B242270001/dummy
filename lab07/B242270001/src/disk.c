#include "fs.h"

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int disk_create(const char *path)
{
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror(path);
        return -1;
    }
    if (ftruncate(fd, (off_t)DISK_BLOCKS * BLOCK_SIZE) < 0) {
        perror("ftruncate");
        close(fd);
        return -1;
    }
    return fd;
}

int bread(struct fs *fs, uint32_t bno, void *buf)
{
    if (bno >= DISK_BLOCKS) {
        fprintf(stderr, "bread: блок %u хязгаараас гарсан\n", bno);
        return -1;
    }
    ssize_t r = pread(fs->fd, buf, BLOCK_SIZE, (off_t)bno * BLOCK_SIZE);
    return r == BLOCK_SIZE ? 0 : -1;
}

int bwrite(struct fs *fs, uint32_t bno, const void *buf)
{
    if (bno >= DISK_BLOCKS) {
        fprintf(stderr, "bwrite: блок %u хязгаараас гарсан\n", bno);
        return -1;
    }
    ssize_t r = pwrite(fs->fd, buf, BLOCK_SIZE, (off_t)bno * BLOCK_SIZE);
    return r == BLOCK_SIZE ? 0 : -1;
}
