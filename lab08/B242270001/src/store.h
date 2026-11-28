/*
 * store.h — хандалтын матрицыг хадгалах нийтлэг интерфейс.
 *
 * Хоёр хэрэгжүүлэлт байна:
 *   acl.c — багана бүр (объект бүр) өөрийн субъектуудын холбоост жагсаалттай
 *   cap.c — мөр бүр  (субъект бүр) өөрийн объектуудын холбоост жагсаалттай
 *
 * Субъект, объектын нэрийг main.c дахь symtab (hash table) бүхэл тоон
 * ID болгон хувиргана; store зөвхөн ID-тай ажиллана. ID нь 0-ээс эхэлсэн,
 * давхцалгүй, шинэ нэр гарах бүрт нэгээр өснө.
 */
#ifndef STORE_H
#define STORE_H

#include <stddef.h>

#define R_READ  1u
#define R_WRITE 2u

typedef void (*list_cb)(void *ctx, int obj, unsigned rights);

struct store_ops {
    const char *name;
    void    *(*create)(void);
    void     (*destroy)(void *st);
    /* (s, o) нүдний эрх (R_READ | R_WRITE), байхгүй бол 0 */
    unsigned (*get)(void *st, int subj, int obj);
    /* эрх нэмэх (OR) */
    void     (*grant)(void *st, int subj, int obj, unsigned rights);
    /* эрх хасах (AND NOT); нүд хоосон болбол элементийг устгана */
    void     (*revoke)(void *st, int subj, int obj, unsigned rights);
    /* субъектийн бүх эрхийг устгаж, нөлөөлсөн объектын тоог буцаана */
    int      (*revoke_all)(void *st, int subj);
    /* субъектийн хоосон биш нүд бүрд cb дуудна (дараалал чухал биш) */
    void     (*list)(void *st, int subj, list_cb cb, void *ctx);
};

extern const struct store_ops acl_ops;
extern const struct store_ops cap_ops;

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);

#endif
