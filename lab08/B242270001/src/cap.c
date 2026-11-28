/*
 * cap.c — Capability List: матрицын мөр бүрийг хадгална.
 *
 *   cap[s] -> {obj, rights} -> {obj, rights} -> ... -> NULL
 *
 * Субъект бүр (s) өөрийн хандах эрхтэй объектуудын дан холбоост
 * жагсаалттай. K_s = субъект s-ийн жагсаалтын урт.
 *
 *   get / grant / revoke : O(K_s)   — нэг мөрийн жагсаалтыг гүйнэ
 *   revoke_all(s)        : O(K_s)   — мөрийг бүхэлд нь чөлөөлнө
 *   list(s)              : O(K_s)
 */
#include <stdlib.h>

#include "store.h"

struct cent {
    int obj;
    unsigned rights;
    struct cent *next;
};

struct cap {
    struct cent **row;  /* row[s] — субъект s-ийн жагсаалтын толгой */
    int nrow;
};

static void *cap_create(void)
{
    struct cap *c = xmalloc(sizeof *c);
    c->row = NULL;
    c->nrow = 0;
    return c;
}

static void free_row(struct cent *e)
{
    while (e) {
        struct cent *n = e->next;
        free(e);
        e = n;
    }
}

static void cap_destroy(void *st)
{
    struct cap *c = st;
    for (int s = 0; s < c->nrow; s++)
        free_row(c->row[s]);
    free(c->row);
    free(c);
}

static void ensure_row(struct cap *c, int subj)
{
    if (subj < c->nrow)
        return;
    int n = c->nrow ? c->nrow : 16;
    while (n <= subj)
        n *= 2;
    c->row = xrealloc(c->row, (size_t)n * sizeof *c->row);
    for (int i = c->nrow; i < n; i++)
        c->row[i] = NULL;
    c->nrow = n;
}

static unsigned cap_get(void *st, int subj, int obj)
{
    struct cap *c = st;
    if (subj >= c->nrow)
        return 0;
    for (struct cent *e = c->row[subj]; e; e = e->next)
        if (e->obj == obj)
            return e->rights;
    return 0;
}

static void cap_grant(void *st, int subj, int obj, unsigned rights)
{
    struct cap *c = st;
    ensure_row(c, subj);
    for (struct cent *e = c->row[subj]; e; e = e->next) {
        if (e->obj == obj) {
            e->rights |= rights;
            return;
        }
    }
    struct cent *e = xmalloc(sizeof *e);
    e->obj = obj;
    e->rights = rights;
    e->next = c->row[subj];
    c->row[subj] = e;
}

static void cap_revoke(void *st, int subj, int obj, unsigned rights)
{
    struct cap *c = st;
    if (subj >= c->nrow)
        return;
    for (struct cent **pp = &c->row[subj]; *pp; pp = &(*pp)->next) {
        struct cent *e = *pp;
        if (e->obj != obj)
            continue;
        e->rights &= ~rights;
        if (!e->rights) {
            *pp = e->next;
            free(e);
        }
        return;
    }
}

static int cap_revoke_all(void *st, int subj)
{
    struct cap *c = st;
    if (subj >= c->nrow)
        return 0;
    int count = 0;
    for (struct cent *e = c->row[subj]; e; e = e->next)
        count++;
    free_row(c->row[subj]);
    c->row[subj] = NULL;
    return count;
}

static void cap_list(void *st, int subj, list_cb cb, void *ctx)
{
    struct cap *c = st;
    if (subj >= c->nrow)
        return;
    for (struct cent *e = c->row[subj]; e; e = e->next)
        cb(ctx, e->obj, e->rights);
}

const struct store_ops cap_ops = {
    .name = "cap",
    .create = cap_create,
    .destroy = cap_destroy,
    .get = cap_get,
    .grant = cap_grant,
    .revoke = cap_revoke,
    .revoke_all = cap_revoke_all,
    .list = cap_list,
};
