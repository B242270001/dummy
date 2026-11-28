#include "fs.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "хэрэглээ: %s disk.img\n", argv[0]);
        return 1;
    }

    struct fs fs;
    fs.fd = disk_create(argv[1]);
    if (fs.fd < 0)
        return 1;

    struct superblock *sb = &fs.sb;
    memset(sb, 0, sizeof *sb);
    sb->magic = MNUFS_MAGIC;
    sb->block_size = BLOCK_SIZE;
    sb->total_blocks = DISK_BLOCKS;
    sb->inode_count = INODE_COUNT;
    sb->inode_bitmap = 1;
    sb->inode_table = 2;
    sb->inode_table_blocks = INODE_COUNT / INODES_PER_BLOCK;
    sb->data_bitmap = sb->inode_table + sb->inode_table_blocks;
    sb->data_start = sb->data_bitmap + 1;

    uint8_t buf[BLOCK_SIZE];

    memset(buf, 0, sizeof buf);
    memcpy(buf, sb, sizeof *sb);
    if (bwrite(&fs, 0, buf) < 0)
        goto fail;

    memset(buf, 0, sizeof buf);
    bitmap_set(buf, 0);
    bitmap_set(buf, ROOT_INUM);
    if (bwrite(&fs, sb->inode_bitmap, buf) < 0)
        goto fail;

    memset(buf, 0, sizeof buf);
    for (uint32_t i = 0; i < sb->inode_table_blocks; i++)
        if (bwrite(&fs, sb->inode_table + i, buf) < 0)
            goto fail;

    memset(buf, 0, sizeof buf);
    for (uint32_t b = 0; b < sb->data_start; b++)
        bitmap_set(buf, b);
    if (bwrite(&fs, sb->data_bitmap, buf) < 0)
        goto fail;

    struct inode root;
    memset(&root, 0, sizeof root);
    root.type = T_DIR;
    if (inode_write(&fs, ROOT_INUM, &root) < 0)
        goto fail;

    fs_close(&fs);
    return 0;

fail:
    fprintf(stderr, "%s: форматлаж чадсангүй\n", argv[1]);
    fs_close(&fs);
    return 1;
}
