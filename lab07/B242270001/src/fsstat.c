#include "fs.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "хэрэглээ: %s disk.img\n", argv[0]);
        return 1;
    }

    struct fs fs;
    if (fs_open(&fs, argv[1]) < 0)
        return 1;

    uint32_t free_blocks, free_inodes;
    if (fs_count_free(&fs, &free_blocks, &free_inodes) < 0) {
        fs_close(&fs);
        return 1;
    }
    printf("block size:  %u\n", fs.sb.block_size);
    printf("data blocks: %u total, %u free\n",
           fs.sb.total_blocks - fs.sb.data_start, free_blocks);
    printf("inodes:      %u total, %u free\n",
           fs.sb.inode_count, free_inodes);
    fs_close(&fs);
    return 0;
}
