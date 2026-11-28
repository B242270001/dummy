#include "fs.h"

#include <string.h>

/*
 * Data bitmap-аас анхны чөлөөт блокийг (first-fit) олж хуваарилна.
 * Шинэ блокийг тэглэж бичнэ: шууд бус блок шинээр үүсэхэд дотор нь
 * хуучин "хогийн" заагч үлдэхээс сэргийлнэ.
 */
uint32_t block_alloc(struct fs *fs)
{
    uint8_t map[BLOCK_SIZE];

    if (bread(fs, fs->sb.data_bitmap, map) < 0)
        return 0;
    for (uint32_t b = fs->sb.data_start; b < fs->sb.total_blocks; b++) {
        if (bitmap_get(map, b))
            continue;
        bitmap_set(map, b);
        if (bwrite(fs, fs->sb.data_bitmap, map) < 0)
            return 0;

        uint8_t zero[BLOCK_SIZE];
        memset(zero, 0, sizeof zero);
        if (bwrite(fs, b, zero) < 0) {
            block_free(fs, b);
            return 0;
        }
        return b;
    }
    return 0;                                 /* диск дүүрсэн */
}

/* Data bitmap дахь bno-ийн битийг цэвэрлэнэ. Мета өгөгдлийн блокийг хамгаална. */
void block_free(struct fs *fs, uint32_t bno)
{
    uint8_t map[BLOCK_SIZE];

    if (bno < fs->sb.data_start || bno >= fs->sb.total_blocks)
        return;
    if (bread(fs, fs->sb.data_bitmap, map) < 0)
        return;
    bitmap_clear(map, bno);
    bwrite(fs, fs->sb.data_bitmap, map);
}
