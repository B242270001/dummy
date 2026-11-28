#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PER_SUBJECT 10

static uint64_t state;

static const char *names[] = {
    "alice", "bob", "carol", "dave", "eve",
    "frank", "grace", "heidi", "ivan", "judy",
};

static const char *rights[] = { "r", "w", "rw" };

static uint64_t seed_hash(const char *s)
{
    uint64_t h = 1469598103934665603ULL;
    for (; *s; s++) {
        h ^= (uint64_t)toupper((unsigned char)*s);
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t next(void)
{
    uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static int rnd(int lo, int hi)
{
    return lo + (int)(next() % (uint64_t)(hi - lo + 1));
}

static void small_policy(void)
{
    int n = rnd(6, 10);
    int m = rnd(8, 15);

    for (int s = 0; s < n; s++) {
        int any = 0;
        for (int o = 0; o < m; o++) {
            if (rnd(1, 10) <= 3) {
                printf("%s\tfile%d\t%s\n", names[s], o + 1, rights[rnd(0, 2)]);
                any = 1;
            }
        }
        if (!any)
            printf("%s\tfile%d\t%s\n", names[s], rnd(1, m), rights[rnd(0, 2)]);
    }
}

static void large_policy(int n)
{
    int k = n < PER_SUBJECT ? n : PER_SUBJECT;
    char *taken = calloc((size_t)n, 1);
    int *picked = malloc((size_t)k * sizeof *picked);
    if (!taken || !picked) {
        perror("malloc");
        exit(1);
    }

    for (int s = 0; s < n; s++) {
        for (int i = 0; i < k; i++) {
            int o;
            do {
                o = rnd(0, n - 1);
            } while (taken[o]);
            taken[o] = 1;
            picked[i] = o;
            printf("s%05d\tf%05d\t%s\n", s + 1, o + 1, rights[rnd(0, 2)]);
        }
        for (int i = 0; i < k; i++)
            taken[picked[i]] = 0;
    }
    free(picked);
    free(taken);
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || argv[1][0] == '\0') {
        fprintf(stderr, "usage: %s <Student-ID> [N]\n", argv[0]);
        return 1;
    }
    state = seed_hash(argv[1]);

    printf("subject\tobject\trights\n");
    if (argc == 3) {
        int n = atoi(argv[2]);
        if (n < 1) {
            fprintf(stderr, "N must be positive\n");
            return 1;
        }
        large_policy(n);
    } else {
        small_policy();
    }
    return 0;
}
