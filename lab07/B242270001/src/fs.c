#include "fs.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* ---- superblock ------------------------------------------------------- */

int fs_open(struct fs *fs, const char *path)
{
    uint8_t buf[BLOCK_SIZE];

    fs->fd = open(path, O_RDWR);
    if (fs->fd < 0) {
        perror(path);
        return -1;
    }
    if (bread(fs, 0, buf) < 0) {
        fprintf(stderr, "%s: superblock уншиж чадсангүй\n", path);
        close(fs->fd);
        return -1;
    }
    memcpy(&fs->sb, buf, sizeof fs->sb);
    if (fs->sb.magic != MNUFS_MAGIC) {
        fprintf(stderr, "%s: mnufs файл систем биш (magic 0x%08X)\n",
                path, fs->sb.magic);
        close(fs->fd);
        return -1;
    }
    return 0;
}

void fs_close(struct fs *fs)
{
    close(fs->fd);
}

/* ---- bitmap ----------------------------------------------------------- */

int bitmap_get(const uint8_t *map, uint32_t i)
{
    return (map[i / 8] >> (i % 8)) & 1;
}

void bitmap_set(uint8_t *map, uint32_t i)
{
    map[i / 8] |= (uint8_t)(1u << (i % 8));
}

void bitmap_clear(uint8_t *map, uint32_t i)
{
    map[i / 8] &= (uint8_t)~(1u << (i % 8));
}

/* ---- i-node ----------------------------------------------------------- */

int inode_read(struct fs *fs, uint32_t inum, struct inode *ip)
{
    uint8_t buf[BLOCK_SIZE];

    if (inum >= fs->sb.inode_count)
        return -1;
    if (bread(fs, fs->sb.inode_table + inum / INODES_PER_BLOCK, buf) < 0)
        return -1;
    memcpy(ip, buf + (inum % INODES_PER_BLOCK) * INODE_SIZE, INODE_SIZE);
    return 0;
}

int inode_write(struct fs *fs, uint32_t inum, const struct inode *ip)
{
    uint8_t buf[BLOCK_SIZE];
    uint32_t bno = fs->sb.inode_table + inum / INODES_PER_BLOCK;

    if (inum >= fs->sb.inode_count)
        return -1;
    if (bread(fs, bno, buf) < 0)
        return -1;
    memcpy(buf + (inum % INODES_PER_BLOCK) * INODE_SIZE, ip, INODE_SIZE);
    return bwrite(fs, bno, buf);
}

uint32_t inode_alloc(struct fs *fs, uint16_t type)
{
    uint8_t map[BLOCK_SIZE];

    if (bread(fs, fs->sb.inode_bitmap, map) < 0)
        return 0;
    for (uint32_t i = 1; i < fs->sb.inode_count; i++) {
        if (!bitmap_get(map, i)) {
            bitmap_set(map, i);
            if (bwrite(fs, fs->sb.inode_bitmap, map) < 0)
                return 0;

            struct inode ino;
            memset(&ino, 0, sizeof ino);
            ino.type = type;
            if (inode_write(fs, i, &ino) < 0)
                return 0;
            return i;
        }
    }
    return 0;
}

void inode_free(struct fs *fs, uint32_t inum)
{
    uint8_t map[BLOCK_SIZE];
    struct inode ino;

    memset(&ino, 0, sizeof ino);
    inode_write(fs, inum, &ino);
    if (bread(fs, fs->sb.inode_bitmap, map) < 0)
        return;
    bitmap_clear(map, inum);
    bwrite(fs, fs->sb.inode_bitmap, map);
}

ssize_t file_read(struct fs *fs, struct inode *ip, uint32_t off,
                  void *buf, uint32_t n)
{
    uint8_t block[BLOCK_SIZE];
    uint8_t *dst = buf;
    uint32_t done = 0;

    if (off >= ip->size)
        return 0;
    if (n > ip->size - off)
        n = ip->size - off;

    while (done < n) {
        uint32_t fbn = (off + done) / BLOCK_SIZE;
        uint32_t boff = (off + done) % BLOCK_SIZE;
        uint32_t chunk = BLOCK_SIZE - boff;
        if (chunk > n - done)
            chunk = n - done;

        uint32_t bno = inode_bmap(fs, ip, fbn, 0);
        if (bno == 0)
            memset(block, 0, sizeof block);       /* бичигдээгүй блок */
        else if (bread(fs, bno, block) < 0)
            return -1;
        memcpy(dst + done, block + boff, chunk);
        done += chunk;
    }
    return (ssize_t)done;
}

ssize_t file_write(struct fs *fs, uint32_t inum, struct inode *ip,
                   uint32_t off, const void *buf, uint32_t n)
{
    uint8_t block[BLOCK_SIZE];
    const uint8_t *src = buf;
    uint32_t done = 0;

    if ((uint64_t)off + n > MAX_FILE_SIZE)
        return -1;

    while (done < n) {
        uint32_t fbn = (off + done) / BLOCK_SIZE;
        uint32_t boff = (off + done) % BLOCK_SIZE;
        uint32_t chunk = BLOCK_SIZE - boff;
        if (chunk > n - done)
            chunk = n - done;

        uint32_t bno = inode_bmap(fs, ip, fbn, 1);
        if (bno == 0) {
            inode_write(fs, inum, ip);
            return -1;
        }
        if (chunk < BLOCK_SIZE && bread(fs, bno, block) < 0)
            return -1;
        memcpy(block + boff, src + done, chunk);
        if (bwrite(fs, bno, block) < 0)
            return -1;
        done += chunk;
    }
    if (off + done > ip->size)
        ip->size = off + done;
    if (inode_write(fs, inum, ip) < 0)
        return -1;
    return (ssize_t)done;
}

/* ---- статистик -------------------------------------------------------- */

int fs_count_free(struct fs *fs, uint32_t *free_blocks, uint32_t *free_inodes)
{
    uint8_t map[BLOCK_SIZE];

    if (bread(fs, fs->sb.data_bitmap, map) < 0)
        return -1;
    *free_blocks = 0;
    for (uint32_t b = fs->sb.data_start; b < fs->sb.total_blocks; b++)
        if (!bitmap_get(map, b))
            (*free_blocks)++;

    if (bread(fs, fs->sb.inode_bitmap, map) < 0)
        return -1;
    *free_inodes = 0;
    for (uint32_t i = 0; i < fs->sb.inode_count; i++)
        if (!bitmap_get(map, i))
            (*free_inodes)++;
    return 0;
}

/* ---- зам --------------------------------------------------------------- */

const char *path_to_name(const char *path)
{
    if (path[0] != '/')
        return NULL;
    const char *name = path + 1;
    size_t len = strlen(name);
    if (len == 0 || len >= NAME_LEN || strchr(name, '/') != NULL)
        return NULL;
    return name;
}
