/*
 * acl.c — Access Control List: матрицын багана бүрийг хадгална.
 *
 *   acl[o] -> {subj, rights} -> {subj, rights} -> ... -> NULL
 *
 * Объект бүр (o) өөрт хандах эрхтэй субъектуудын дан холбоост жагсаалттай.
 * Хоосон нүд санах ой эзлэхгүй. L_o = объект o-ийн жагсаалтын урт.
 *
 *   get / grant / revoke : O(L_o)          — нэг баганын жагсаалтыг гүйнэ
 *   revoke_all(s)        : O(m + E)        — бүх m баганыг гүйх ёстой
 *   list(s)              : O(m + E)        — мөн адил
 * (E = матрицын хоосон биш нүдний нийт тоо)
 */
#include <stdlib.h>

#include "store.h"

struct ace {
    int subj;
    unsigned rights;
    struct ace *next;
};

struct acl {
    struct ace **col;   /* col[o] — объект o-ийн жагсаалтын толгой */
    int ncol;           /* хуваарилсан баганын тоо */
};

static void *acl_create(void)
{
    struct acl *a = xmalloc(sizeof *a);
    a->col = NULL;
    a->ncol = 0;
    return a;
}

static void acl_destroy(void *st)
{
    struct acl *a = st;
    for (int o = 0; o < a->ncol; o++) {
        struct ace *e = a->col[o];
        while (e) {
            struct ace *n = e->next;
            free(e);
            e = n;
        }
    }
    free(a->col);
    free(a);
}

static void ensure_col(struct acl *a, int obj)
{
    if (obj < a->ncol)
        return;
    int n = a->ncol ? a->ncol : 16;
    while (n <= obj)
        n *= 2;
    a->col = xrealloc(a->col, (size_t)n * sizeof *a->col);
    for (int i = a->ncol; i < n; i++)
        a->col[i] = NULL;
    a->ncol = n;
}

static unsigned acl_get(void *st, int subj, int obj)
{
    struct acl *a = st;
    if (obj >= a->ncol)
        return 0;
    for (struct ace *e = a->col[obj]; e; e = e->next)
        if (e->subj == subj)
            return e->rights;
    return 0;
}

static void acl_grant(void *st, int subj, int obj, unsigned rights)
{
    struct acl *a = st;
    ensure_col(a, obj);
    for (struct ace *e = a->col[obj]; e; e = e->next) {
        if (e->subj == subj) {
            e->rights |= rights;
            return;
        }
    }
    struct ace *e = xmalloc(sizeof *e);
    e->subj = subj;
    e->rights = rights;
    e->next = a->col[obj];
    a->col[obj] = e;
}

static void acl_revoke(void *st, int subj, int obj, unsigned rights)
{
    struct acl *a = st;
    if (obj >= a->ncol)
        return;
    for (struct ace **pp = &a->col[obj]; *pp; pp = &(*pp)->next) {
        struct ace *e = *pp;
        if (e->subj != subj)
            continue;
        e->rights &= ~rights;
        if (!e->rights) {
            *pp = e->next;
            free(e);
        }
        return;
    }
}

static int acl_revoke_all(void *st, int subj)
{
    struct acl *a = st;
    int count = 0;
    /* Субъект аль баганад байгааг мэдэх арга байхгүй тул бүгдийг шалгана. */
    for (int o = 0; o < a->ncol; o++) {
        for (struct ace **pp = &a->col[o]; *pp; pp = &(*pp)->next) {
            if ((*pp)->subj == subj) {
                struct ace *e = *pp;
                *pp = e->next;
                free(e);
                count++;
                break;          /* нэг баганад субъект нэг л удаа орно */
            }
        }
    }
    return count;
}

static void acl_list(void *st, int subj, list_cb cb, void *ctx)
{
    struct acl *a = st;
    for (int o = 0; o < a->ncol; o++)
        for (struct ace *e = a->col[o]; e; e = e->next)
            if (e->subj == subj) {
                cb(ctx, o, e->rights);
                break;
            }
}

const struct store_ops acl_ops = {
    .name = "acl",
    .create = acl_create,
    .destroy = acl_destroy,
    .get = acl_get,
    .grant = acl_grant,
    .revoke = acl_revoke,
    .revoke_all = acl_revoke_all,
    .list = acl_list,
};
