/*
 * mnufs --- Лаб 7-ийн сургалтын файл систем.
 *
 * Дискний бүтэц (512 KB, блок 512 B, нийт 1024 блок):
 *
 *   блок 0      superblock
 *   блок 1      i-node bitmap
 *   блок 2--9   i-node хүснэгт (128 i-node, блок бүрт 16)
 *   блок 10     data bitmap
 *   блок 11--   data блокууд (1013 блок)
 *
 * Блокийн дугаарыг uint16_t-ээр хадгална (1024 < 65536). Тиймээс шууд бус
 * блокт 512 / 2 = 256 заагч багтаж, файлын дээд хэмжээ
 * (8 + 256) * 512 B = 132 KB болно.
 *
 * Блокийн дугаар 0 нь "блок байхгүй" гэсэн утгатай. 0-р блок нь superblock
 * тул хэзээ ч data блок болохгүй.
 */
#ifndef MNUFS_FS_H
#define MNUFS_FS_H

#include <stdint.h>
#include <sys/types.h>

#define BLOCK_SIZE      512
#define DISK_BLOCKS     1024u
#define MNUFS_MAGIC     0x4D4E5546u   /* "MNUF" */

#define INODE_COUNT     128u
#define INODE_SIZE      32u
#define INODES_PER_BLOCK (BLOCK_SIZE / INODE_SIZE)          /* 16 */

#define NDIRECT         8
#define PTRS_PER_BLOCK  (BLOCK_SIZE / sizeof(uint16_t))     /* 256 */
#define MAX_FILE_BLOCKS (NDIRECT + PTRS_PER_BLOCK)          /* 264 */
#define MAX_FILE_SIZE   (MAX_FILE_BLOCKS * BLOCK_SIZE)      /* 135168 */

#define ROOT_INUM       1u   /* 0-р i-node ашиглагдахгүй ("хоосон" гэсэн утга) */

#define T_FREE 0
#define T_FILE 1
#define T_DIR  2

#define NAME_LEN        30   /* NUL тэмдэгтийг оруулаад */
#define DIRENT_SIZE     32u
#define DIRENTS_PER_BLOCK (BLOCK_SIZE / DIRENT_SIZE)        /* 16 */

struct superblock {
    uint32_t magic;
    uint32_t block_size;
    uint32_t total_blocks;
    uint32_t inode_count;
    uint32_t inode_bitmap;        /* i-node bitmap-ийн блок */
    uint32_t inode_table;         /* i-node хүснэгтийн эхний блок */
    uint32_t inode_table_blocks;
    uint32_t data_bitmap;         /* data bitmap-ийн блок */
    uint32_t data_start;          /* эхний data блок */
};

struct inode {
    uint16_t type;                /* T_FREE, T_FILE, T_DIR */
    uint16_t reserved;
    uint32_t size;                /* файлын хэмжээ, байтаар */
    uint16_t direct[NDIRECT];     /* шууд заагчууд */
    uint16_t indirect;            /* нэг шатлалт шууд бус заагч */
    uint16_t pad[3];
};

struct dirent {
    uint16_t inum;                /* 0 бол хоосон мөр */
    char     name[NAME_LEN];
};

_Static_assert(sizeof(struct inode) == INODE_SIZE, "inode must be 32 bytes");
_Static_assert(sizeof(struct dirent) == DIRENT_SIZE, "dirent must be 32 bytes");
_Static_assert(sizeof(struct superblock) <= BLOCK_SIZE, "superblock too big");

struct fs {
    int fd;
    struct superblock sb;
};

/* ---- disk.c (бэлэн) ------------------------------------------------- */
int  disk_create(const char *path);              /* хоосон 512 KB файл */
int  bread(struct fs *fs, uint32_t bno, void *buf);
int  bwrite(struct fs *fs, uint32_t bno, const void *buf);

/* ---- fs.c (бэлэн) --------------------------------------------------- */
int  fs_open(struct fs *fs, const char *path);   /* magic number шалгана */
void fs_close(struct fs *fs);

int  bitmap_get(const uint8_t *map, uint32_t i);
void bitmap_set(uint8_t *map, uint32_t i);
void bitmap_clear(uint8_t *map, uint32_t i);

int  inode_read(struct fs *fs, uint32_t inum, struct inode *ip);
int  inode_write(struct fs *fs, uint32_t inum, const struct inode *ip);
uint32_t inode_alloc(struct fs *fs, uint16_t type);  /* 0 бол дүүрсэн */
void inode_free(struct fs *fs, uint32_t inum);

ssize_t file_read(struct fs *fs, struct inode *ip, uint32_t off,
                  void *buf, uint32_t n);
ssize_t file_write(struct fs *fs, uint32_t inum, struct inode *ip,
                   uint32_t off, const void *buf, uint32_t n);

int  fs_count_free(struct fs *fs, uint32_t *free_blocks,
                   uint32_t *free_inodes);
const char *path_to_name(const char *path);      /* "/a" -> "a" */

/* ---- alloc.c: блок хуваарилалт (оюутан) ----------------------------- */
uint32_t block_alloc(struct fs *fs);             /* 0 бол дүүрсэн */
void     block_free(struct fs *fs, uint32_t bno);

/* ---- inode.c: шууд бус заагч (оюутан) ------------------------------- */
uint32_t inode_bmap(struct fs *fs, struct inode *ip, uint32_t fbn, int alloc);
void     inode_truncate(struct fs *fs, struct inode *ip);

/* ---- dir.c: хавтас ----------------------------------------------------- */
int      dir_list(struct fs *fs);                /* бэлэн, жишээ */
uint32_t dir_lookup(struct fs *fs, const char *name);          /* оюутан */
int      dir_add(struct fs *fs, const char *name, uint32_t inum); /* оюутан */
uint32_t dir_remove(struct fs *fs, const char *name);          /* оюутан */

#endif
