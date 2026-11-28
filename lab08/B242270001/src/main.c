/*
 * accessctl — хандалтын матрицыг ACL эсвэл capability list хэлбэрээр
 * хадгалж, check/grant/revoke/revoke-all/list командуудад хариулна.
 *
 *   ./accessctl -m acl|cap -f policy.tsv
 *
 * Командыг stdin-ээс мөр мөрөөр уншина. stdin терминал бол "> " prompt
 * гаргаж зөвхөн хариуг хэвлэнэ; файл/pipe бол "> <команд> -> <хариу>"
 * хэлбэрээр (log-д тохиромжтой) хэвлэнэ.
 */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "store.h"

/* ------------------------------------------------------------------ */
/* Санах ой                                                            */

void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) {
        perror("malloc");
        exit(1);
    }
    return p;
}

void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (!p) {
        perror("realloc");
        exit(1);
    }
    return p;
}

/* ------------------------------------------------------------------ */
/* Нэр -> ID (open addressing hash table). Хоёр горимд ижил.            */

struct symtab {
    char **name;        /* name[id] */
    int n, cap;
    int *slot;          /* slot[h] = id, -1 бол хоосон */
    int nslot;          /* 2-ын зэрэг */
};

static uint64_t hash_str(const char *s)
{
    uint64_t h = 1469598103934665603ULL;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 1099511628211ULL;
    }
    return h;
}

static void sym_init(struct symtab *t)
{
    t->name = NULL;
    t->n = t->cap = 0;
    t->nslot = 64;
    t->slot = xmalloc((size_t)t->nslot * sizeof *t->slot);
    for (int i = 0; i < t->nslot; i++)
        t->slot[i] = -1;
}

static void sym_free(struct symtab *t)
{
    for (int i = 0; i < t->n; i++)
        free(t->name[i]);
    free(t->name);
    free(t->slot);
}

static void sym_rehash(struct symtab *t)
{
    free(t->slot);
    t->nslot *= 2;
    t->slot = xmalloc((size_t)t->nslot * sizeof *t->slot);
    for (int i = 0; i < t->nslot; i++)
        t->slot[i] = -1;
    for (int id = 0; id < t->n; id++) {
        size_t h = hash_str(t->name[id]) & (size_t)(t->nslot - 1);
        while (t->slot[h] >= 0)
            h = (h + 1) & (size_t)(t->nslot - 1);
        t->slot[h] = id;
    }
}

/* Олдвол ID, үгүй бол create=1 үед шинээр нэмнэ, create=0 үед -1. */
static int sym_lookup(struct symtab *t, const char *s, int create)
{
    size_t mask = (size_t)(t->nslot - 1);
    size_t h = hash_str(s) & mask;
    while (t->slot[h] >= 0) {
        if (strcmp(t->name[t->slot[h]], s) == 0)
            return t->slot[h];
        h = (h + 1) & mask;
    }
    if (!create)
        return -1;
    if (t->n == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 64;
        t->name = xrealloc(t->name, (size_t)t->cap * sizeof *t->name);
    }
    int id = t->n++;
    t->name[id] = strdup(s);
    if (!t->name[id]) {
        perror("strdup");
        exit(1);
    }
    t->slot[h] = id;
    if (2 * t->n > t->nslot)
        sym_rehash(t);
    return id;
}

/* ------------------------------------------------------------------ */

static const struct store_ops *ops;
static void *st;
static struct symtab subjects, objects;

/* "r", "w", "rw", "read", "write" -> бит. Алдаатай бол 0. */
static unsigned parse_rights(const char *s)
{
    if (!strcmp(s, "read"))
        return R_READ;
    if (!strcmp(s, "write"))
        return R_WRITE;
    if (!*s)
        return 0;
    unsigned r = 0;
    for (; *s; s++) {
        if (*s == 'r')
            r |= R_READ;
        else if (*s == 'w')
            r |= R_WRITE;
        else
            return 0;
    }
    return r;
}

static const char *rights_str(unsigned r)
{
    switch (r & (R_READ | R_WRITE)) {
    case R_READ:            return "r";
    case R_WRITE:           return "w";
    case R_READ | R_WRITE:  return "rw";
    default:                return "-";
    }
}

/* Байгалийн эрэмбэ: "file2" < "file10". */
static int natcmp(const char *a, const char *b)
{
    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            while (*a == '0') a++;
            while (*b == '0') b++;
            size_t la = 0, lb = 0;
            while (isdigit((unsigned char)a[la])) la++;
            while (isdigit((unsigned char)b[lb])) lb++;
            if (la != lb)
                return la < lb ? -1 : 1;
            int c = strncmp(a, b, la);
            if (c)
                return c;
            a += la;
            b += lb;
        } else {
            if (*a != *b)
                return (unsigned char)*a - (unsigned char)*b;
            a++;
            b++;
        }
    }
    return (unsigned char)*a - (unsigned char)*b;
}

struct pair {
    int obj;
    unsigned rights;
};

struct pairbuf {
    struct pair *v;
    int n, cap;
};

static void collect_cb(void *ctx, int obj, unsigned rights)
{
    struct pairbuf *b = ctx;
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 16;
        b->v = xrealloc(b->v, (size_t)b->cap * sizeof *b->v);
    }
    b->v[b->n].obj = obj;
    b->v[b->n].rights = rights;
    b->n++;
}

static int pair_cmp(const void *x, const void *y)
{
    const struct pair *a = x, *b = y;
    return natcmp(objects.name[a->obj], objects.name[b->obj]);
}

/* ------------------------------------------------------------------ */
/* Policy файл ачаалах                                                 */

static int load_policy(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        perror(path);
        return -1;
    }
    char *line = NULL;
    size_t cap = 0;
    int lineno = 0, rows = 0;
    while (getline(&line, &cap, f) != -1) {
        lineno++;
        char *sv = NULL;
        char *s = strtok_r(line, "\t\r\n ", &sv);
        char *o = strtok_r(NULL, "\t\r\n ", &sv);
        char *r = strtok_r(NULL, "\t\r\n ", &sv);
        if (!s || *s == '#')
            continue;
        if (lineno == 1 && !strcmp(s, "subject"))
            continue;           /* толгой мөр */
        unsigned bits = r ? parse_rights(r) : 0;
        if (!o || !bits) {
            fprintf(stderr, "%s:%d: буруу мөр\n", path, lineno);
            continue;
        }
        ops->grant(st, sym_lookup(&subjects, s, 1),
                   sym_lookup(&objects, o, 1), bits);
        rows++;
    }
    free(line);
    fclose(f);
    return rows;
}

/* ------------------------------------------------------------------ */
/* Хэмжилт: bench <check|list|revoke-all> [reps]                        */

static double now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

static uint64_t rng = 88172645463325252ULL;
static uint64_t xorshift(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

static void nop_cb(void *ctx, int obj, unsigned rights)
{
    (void)obj;
    (void)rights;
    (*(volatile int *)ctx)++;
}

static void bench(FILE *out, const char *op, int reps)
{
    if (subjects.n == 0 || objects.n == 0) {
        fprintf(out, "ERROR: хоосон policy\n");
        return;
    }
    double total = 0;
    struct pairbuf snap = {0};
    volatile int sink = 0;

    for (int i = 0; i < reps; i++) {
        int s = (int)(xorshift() % (uint64_t)subjects.n);
        if (!strcmp(op, "check")) {
            int o = (int)(xorshift() % (uint64_t)objects.n);
            double t0 = now_ns();
            sink += (int)ops->get(st, s, o);
            total += now_ns() - t0;
        } else if (!strcmp(op, "list")) {
            double t0 = now_ns();
            ops->list(st, s, nop_cb, (void *)&sink);
            total += now_ns() - t0;
        } else if (!strcmp(op, "revoke-all")) {
            /* эрхийг хадгалж аваад (хугацаанд орохгүй) буцааж сэргээнэ */
            snap.n = 0;
            ops->list(st, s, collect_cb, &snap);
            double t0 = now_ns();
            sink += ops->revoke_all(st, s);
            total += now_ns() - t0;
            for (int k = 0; k < snap.n; k++)
                ops->grant(st, s, snap.v[k].obj, snap.v[k].rights);
        } else {
            fprintf(out, "ERROR: bench check|list|revoke-all [reps]\n");
            return;
        }
    }
    free(snap.v);
    fprintf(out, "bench mode=%s op=%s n=%d m=%d reps=%d avg_ns=%.1f\n",
            ops->name, op, subjects.n, objects.n, reps, total / reps);
}

/* ------------------------------------------------------------------ */
/* Командууд                                                           */

static void usage_cmds(FILE *out)
{
    fputs("commands:\n"
          "  check <subj> <obj> read|write     -> GRANTED | DENIED\n"
          "  grant <subj> <obj> read|write|rw  -> OK\n"
          "  revoke <subj> <obj> read|write|rw -> OK\n"
          "  revoke-all <subj>                 -> OK (k objects)\n"
          "  list <subj>                       -> obj:rights ...\n"
          "  bench check|list|revoke-all [reps]\n"
          "  help | quit\n", out);
}

/* 1 буцаавал гарна */
static int run_command(char *line, FILE *out, int echo)
{
    char *argv[8];
    int argc = 0;
    char *sv = NULL;
    char orig[512];
    snprintf(orig, sizeof orig, "%s", line);
    orig[strcspn(orig, "\r\n")] = '\0';

    for (char *t = strtok_r(line, " \t\r\n", &sv); t && argc < 8;
         t = strtok_r(NULL, " \t\r\n", &sv))
        argv[argc++] = t;
    if (argc == 0 || argv[0][0] == '#')
        return 0;
    if (!strcmp(argv[0], "quit") || !strcmp(argv[0], "exit"))
        return 1;
    if (!strcmp(argv[0], "help")) {
        usage_cmds(out);
        return 0;
    }
    if (!strcmp(argv[0], "bench")) {
        int reps = argc > 2 ? atoi(argv[2]) : 1000;
        bench(out, argc > 1 ? argv[1] : "", reps > 0 ? reps : 1000);
        return 0;
    }

    if (echo)
        fprintf(out, "> %s -> ", orig);

    const char *cmd = argv[0];
    if (!strcmp(cmd, "check") && argc == 4) {
        unsigned want = parse_rights(argv[3]);
        if (!want) {
            fputs("ERROR: эрх read|write байна\n", out);
            return 0;
        }
        int s = sym_lookup(&subjects, argv[1], 0);
        int o = sym_lookup(&objects, argv[2], 0);
        unsigned have = (s < 0 || o < 0) ? 0 : ops->get(st, s, o);
        fputs((have & want) == want ? "GRANTED\n" : "DENIED\n", out);
    } else if ((!strcmp(cmd, "grant") || !strcmp(cmd, "revoke")) && argc == 4) {
        unsigned r = parse_rights(argv[3]);
        if (!r) {
            fputs("ERROR: эрх read|write|rw байна\n", out);
            return 0;
        }
        if (cmd[0] == 'g') {
            ops->grant(st, sym_lookup(&subjects, argv[1], 1),
                       sym_lookup(&objects, argv[2], 1), r);
        } else {
            int s = sym_lookup(&subjects, argv[1], 0);
            int o = sym_lookup(&objects, argv[2], 0);
            if (s >= 0 && o >= 0)
                ops->revoke(st, s, o, r);
        }
        fputs("OK\n", out);
    } else if (!strcmp(cmd, "revoke-all") && argc == 2) {
        int s = sym_lookup(&subjects, argv[1], 0);
        int k = s < 0 ? 0 : ops->revoke_all(st, s);
        fprintf(out, "OK (%d object%s)\n", k, k == 1 ? "" : "s");
    } else if (!strcmp(cmd, "list") && argc == 2) {
        int s = sym_lookup(&subjects, argv[1], 0);
        struct pairbuf b = {0};
        if (s >= 0)
            ops->list(st, s, collect_cb, &b);
        if (b.n > 1)
            qsort(b.v, (size_t)b.n, sizeof *b.v, pair_cmp);
        if (b.n == 0)
            fputs("(none)", out);
        for (int i = 0; i < b.n; i++)
            fprintf(out, "%s%s:%s", i ? " " : "", objects.name[b.v[i].obj],
                    rights_str(b.v[i].rights));
        fputc('\n', out);
        free(b.v);
    } else {
        fputs("ERROR: буруу команд (help)\n", out);
    }
    return 0;
}

static void usage(const char *prog)
{
    fprintf(stderr, "usage: %s -m acl|cap -f policy.tsv\n", prog);
    exit(2);
}

int main(int argc, char **argv)
{
    const char *mode = NULL, *file = NULL;
    int opt;
    while ((opt = getopt(argc, argv, "m:f:h")) != -1) {
        switch (opt) {
        case 'm': mode = optarg; break;
        case 'f': file = optarg; break;
        default:  usage(argv[0]);
        }
    }
    if (!mode || !file)
        usage(argv[0]);
    if (!strcmp(mode, "acl"))
        ops = &acl_ops;
    else if (!strcmp(mode, "cap"))
        ops = &cap_ops;
    else
        usage(argv[0]);

    st = ops->create();
    sym_init(&subjects);
    sym_init(&objects);
    if (load_policy(file) < 0)
        return 1;

    int tty = isatty(STDIN_FILENO);
    char *line = NULL;
    size_t cap = 0;
    for (;;) {
        if (tty) {
            fputs("> ", stdout);
            fflush(stdout);
        }
        if (getline(&line, &cap, stdin) == -1)
            break;
        if (run_command(line, stdout, !tty))
            break;
        fflush(stdout);
    }
    free(line);
    ops->destroy(st);
    sym_free(&subjects);
    sym_free(&objects);
    return 0;
}
