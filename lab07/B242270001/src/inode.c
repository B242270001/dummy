#include "fs.h"

#include <string.h>

/*
 * Файлын логик блок fbn-ийг дискний блокийн дугаар руу хөрвүүлнэ.
 *   fbn 0..7          -> ip->direct[fbn]
 *   fbn 8..263        -> шууд бус блокийн [fbn - 8]-р заагч
 * alloc != 0 бол байхгүй блокийг (шаардлагатай бол шууд бус блокийг ч)
 * хуваарилна. ip-г зөвхөн санах ойд өөрчилнө; дискэнд file_write бичнэ.
 * 0 буцаавал блок байхгүй эсвэл диск дүүрсэн.
 */
uint32_t inode_bmap(struct fs *fs, struct inode *ip, uint32_t fbn, int alloc)
{
    if (fbn < NDIRECT) {
        if (ip->direct[fbn] == 0 && alloc) {
            uint32_t b = block_alloc(fs);
            if (b == 0)
                return 0;
            ip->direct[fbn] = (uint16_t)b;
        }
        return ip->direct[fbn];
    }

    fbn -= NDIRECT;
    if (fbn >= PTRS_PER_BLOCK)
        return 0;                             /* файлын дээд хэмжээнээс хэтэрсэн */

    if (ip->indirect == 0) {
        if (!alloc)
            return 0;
        uint32_t b = block_alloc(fs);         /* тэглэгдсэн блок ирнэ */
        if (b == 0)
            return 0;
        ip->indirect = (uint16_t)b;
    }

    uint16_t ptrs[PTRS_PER_BLOCK];
    if (bread(fs, ip->indirect, ptrs) < 0)
        return 0;
    if (ptrs[fbn] == 0 && alloc) {
        uint32_t b = block_alloc(fs);
        if (b == 0)
            return 0;
        ptrs[fbn] = (uint16_t)b;
        if (bwrite(fs, ip->indirect, ptrs) < 0) {
            block_free(fs, b);
            return 0;
        }
    }
    return ptrs[fbn];
}

/* Файлын бүх data блок, шууд бус блокийг чөлөөлж хэмжээг 0 болгоно. */
void inode_truncate(struct fs *fs, struct inode *ip)
{
    for (int i = 0; i < NDIRECT; i++) {
        if (ip->direct[i]) {
            block_free(fs, ip->direct[i]);
            ip->direct[i] = 0;
        }
    }
    if (ip->indirect) {
        uint16_t ptrs[PTRS_PER_BLOCK];
        if (bread(fs, ip->indirect, ptrs) == 0)
            for (uint32_t i = 0; i < PTRS_PER_BLOCK; i++)
                if (ptrs[i])
                    block_free(fs, ptrs[i]);
        block_free(fs, ip->indirect);
        ip->indirect = 0;
    }
    ip->size = 0;
}
