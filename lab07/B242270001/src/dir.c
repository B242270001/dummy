#include "fs.h"

#include <stdio.h>
#include <string.h>

int dir_list(struct fs *fs)
{
    struct inode root;
    struct dirent de;

    if (inode_read(fs, ROOT_INUM, &root) < 0)
        return -1;
    for (uint32_t off = 0; off < root.size; off += DIRENT_SIZE) {
        if (file_read(fs, &root, off, &de, DIRENT_SIZE) != DIRENT_SIZE)
            return -1;
        if (de.inum == 0)
            continue;                         /* устгагдсан мөр */
        struct inode ino;
        if (inode_read(fs, de.inum, &ino) < 0)
            return -1;
        printf("%s\t%u\n", de.name, ino.size);
    }
    return 0;
}

/*
 * Хавтас бол dirent (32 B) бичлэгүүдийн дараалал бүхий энгийн файл.
 * inum == 0 мөр нь хоосон (устгагдсан) бөгөөд дахин ашиглагдана.
 * find_entry нь name-тэй мөрийн offset-ийг (*off) ба бичлэгийг буцаана.
 */
static int find_entry(struct fs *fs, struct inode *root, const char *name,
                      uint32_t *off, struct dirent *out)
{
    struct dirent de;

    for (uint32_t o = 0; o < root->size; o += DIRENT_SIZE) {
        if (file_read(fs, root, o, &de, DIRENT_SIZE) != DIRENT_SIZE)
            return -1;
        if (de.inum != 0 && strncmp(de.name, name, NAME_LEN) == 0) {
            if (off)
                *off = o;
            if (out)
                *out = de;
            return 1;
        }
    }
    return 0;
}

uint32_t dir_lookup(struct fs *fs, const char *name)
{
    struct inode root;
    struct dirent de;

    if (inode_read(fs, ROOT_INUM, &root) < 0)
        return 0;
    if (find_entry(fs, &root, name, NULL, &de) != 1)
        return 0;
    return de.inum;
}

int dir_add(struct fs *fs, const char *name, uint32_t inum)
{
    struct inode root;
    struct dirent de;

    if (inum == 0 || strlen(name) >= NAME_LEN)
        return -1;
    if (inode_read(fs, ROOT_INUM, &root) < 0)
        return -1;
    if (find_entry(fs, &root, name, NULL, NULL) != 0)
        return -1;                            /* давхардсан нэр эсвэл алдаа */

    /* Эхний хоосон мөрийг хайна; олдохгүй бол төгсгөлд нэмнэ. */
    uint32_t slot = root.size;
    for (uint32_t o = 0; o < root.size; o += DIRENT_SIZE) {
        if (file_read(fs, &root, o, &de, DIRENT_SIZE) != DIRENT_SIZE)
            return -1;
        if (de.inum == 0) {
            slot = o;
            break;
        }
    }

    memset(&de, 0, sizeof de);
    de.inum = (uint16_t)inum;
    strncpy(de.name, name, NAME_LEN - 1);
    if (file_write(fs, ROOT_INUM, &root, slot, &de, DIRENT_SIZE) != DIRENT_SIZE)
        return -1;
    return 0;
}

uint32_t dir_remove(struct fs *fs, const char *name)
{
    struct inode root;
    struct dirent de;
    uint32_t off;

    if (inode_read(fs, ROOT_INUM, &root) < 0)
        return 0;
    if (find_entry(fs, &root, name, &off, &de) != 1)
        return 0;

    uint32_t inum = de.inum;
    memset(&de, 0, sizeof de);                /* мөрийг хоосон болгоно */
    if (file_write(fs, ROOT_INUM, &root, off, &de, DIRENT_SIZE) != DIRENT_SIZE)
        return 0;
    return inum;
}
