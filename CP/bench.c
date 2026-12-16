#include "allocator.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>

static void *pool_get(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return NULL;
    memset(p, 0, size);
    return p;
}

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static int cmp_double(const void *x, const void *y)
{
    double a = *(const double *)x;
    double b = *(const double *)y;
    return (a > b) - (a < b);
}

static double median(double *v, int n)
{
    qsort(v, (size_t)n, sizeof(double), cmp_double);
    return v[n / 2];
}

static void say(FILE *out, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(out, fmt, ap);
    va_end(ap);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static uint32_t rng_state = 1;

static uint32_t rnd(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

/* Серия: выделить count блоков одного размера, потом все освободить.
   В замер не входят печать и создание пула. Страницы уже тронуты memset. */
static void bench_batch(FILE *out, int kind, size_t pool, size_t req, size_t count, int inner, int reps)
{
    double alloc_ms[8], free_ms[8];
    int r;
    const char *name = kind == ALLOCATOR_POW2 ? "pow2" : "buddy";
    double ops = (double)count * (double)inner;

    for (r = 0; r < reps; r++) {
        void *mem = pool_get(pool);
        Allocator *a = createMemoryAllocator(mem, pool, kind);
        void **ptrs = calloc(count, sizeof(void *));
        size_t i;
        int k;
        double t0, acc_a = 0, acc_f = 0;

        for (k = 0; k < inner; k++) {
            t0 = now_ms();
            for (i = 0; i < count; i++)
                ptrs[i] = alloc(a, req);
            acc_a += now_ms() - t0;
            t0 = now_ms();
            for (i = 0; i < count; i++)
                freeBlock(a, ptrs[count - 1 - i]);
            acc_f += now_ms() - t0;
        }
        alloc_ms[r] = acc_a;
        free_ms[r] = acc_f;
        free(ptrs);
        destroyMemoryAllocator(a);
        munmap(mem, pool);
    }

    say(out, "batch %s req=%zu count=%zu inner=%d alloc_ms=%.3f free_ms=%.3f alloc_ns=%.1f free_ns=%.1f\n",
        name, req, count, inner, median(alloc_ms, reps), median(free_ms, reps),
        median(alloc_ms, reps) * 1e6 / ops, median(free_ms, reps) * 1e6 / ops);
}

/* Пустой пул: выделить один блок и сразу отдать. У двойников это полный
   разрез и полное склеивание. */
static void bench_pingpong(FILE *out, int kind, size_t pool, size_t req, size_t count, int reps)
{
    double ms[8];
    int r;
    const char *name = kind == ALLOCATOR_POW2 ? "pow2" : "buddy";

    for (r = 0; r < reps; r++) {
        void *mem = pool_get(pool);
        Allocator *a = createMemoryAllocator(mem, pool, kind);
        size_t i;
        double t0 = now_ms();
        for (i = 0; i < count; i++) {
            void *p = alloc(a, req);
            freeBlock(a, p);
        }
        ms[r] = now_ms() - t0;
        destroyMemoryAllocator(a);
        munmap(mem, pool);
    }
    say(out, "pingpong %s req=%zu count=%zu ms=%.3f ns=%.1f\n",
        name, req, count, median(ms, reps), median(ms, reps) * 1e6 / (double)count);
}

/* Половина пула занята одинаковыми блоками, дальше случайный free+alloc.
   Близнец обычно занят, поэтому склейки почти нет. */
static void bench_churn(FILE *out, int kind, size_t pool, size_t req, size_t live, size_t ops, int reps)
{
    double ms[8];
    int r;
    const char *name = kind == ALLOCATOR_POW2 ? "pow2" : "buddy";

    for (r = 0; r < reps; r++) {
        void *mem = pool_get(pool);
        Allocator *a = createMemoryAllocator(mem, pool, kind);
        void **ptrs = calloc(live, sizeof(void *));
        size_t i;
        double t0;

        for (i = 0; i < live; i++)
            ptrs[i] = alloc(a, req);
        rng_state = 1;
        t0 = now_ms();
        for (i = 0; i < ops; i++) {
            size_t k = rnd() % live;
            freeBlock(a, ptrs[k]);
            ptrs[k] = alloc(a, req);
        }
        ms[r] = now_ms() - t0;
        free(ptrs);
        destroyMemoryAllocator(a);
        munmap(mem, pool);
    }
    say(out, "churn %s req=%zu live=%zu ops=%zu ms=%.3f ns=%.1f\n",
        name, req, live, ops, median(ms, reps), median(ms, reps) * 1e6 / (double)ops);
}

/* Запросы без освобождения, пока кто-нибудь не откажет.
   Фактор пула = сумма запросов / размер пула.
   Внутренний фактор = сумма запросов / сумма выданных блоков 2^k. */
static void fill_until_fail(FILE *out, int kind, size_t pool, const size_t *sizes, size_t nsizes)
{
    void *mem = pool_get(pool);
    Allocator *a = createMemoryAllocator(mem, pool, kind);
    AllocatorStats st;
    size_t requested = 0, reserved = 0, n = 0;
    const char *name = kind == ALLOCATOR_POW2 ? "pow2" : "buddy";

    for (;;) {
        size_t need = sizes[n % nsizes];
        void *p = alloc(a, need);
        if (!p)
            break;
        requested += need;
        reserved += blockSize(a, p);
        n++;
        if (n > pool)
            break;
    }
    allocatorGetStats(a, &st);
    say(out, "fill %s blocks=%zu requested=%zu reserved=%zu pool=%zu "
        "pool_factor=%.4f inner_factor=%.4f tail=%zu free_lists=%zu failed=%zu\n",
        name, n, requested, reserved, st.pool_size,
        (double)requested / (double)st.pool_size,
        reserved ? (double)requested / (double)reserved : 0.0,
        st.tail_bytes, st.free_list_bytes, st.failed_alloc);
    destroyMemoryAllocator(a);
    munmap(mem, pool);
}

/* Случайные размеры. Одинаковая последовательность для обоих. */
static void fill_random(FILE *out, int kind, size_t pool, uint32_t seed)
{
    size_t seq[4096];
    size_t nseq;
    rng_state = seed;
    nseq = 0;
    while (nseq < 4096) {
        uint32_t pick = rnd() % 10;
        size_t need;
        if (pick < 6)
            need = 8 + rnd() % 57;
        else if (pick < 9)
            need = 65 + rnd() % 192;
        else
            need = 257 + rnd() % 1792;
        seq[nseq++] = need;
    }
    fill_until_fail(out, kind, pool, seq, nseq);
}

static void util_fixed(FILE *out)
{
    size_t one_hundred[] = {100};
    size_t mixed[] = {20, 40, 80, 200, 1000, 50, 300, 70};
    enum { POOL = 1 << 20 };

    fill_until_fail(out, ALLOCATOR_POW2, POOL, one_hundred, 1);
    fill_until_fail(out, ALLOCATOR_BUDDY, POOL, one_hundred, 1);
    fill_until_fail(out, ALLOCATOR_POW2, POOL, mixed, sizeof mixed / sizeof mixed[0]);
    fill_until_fail(out, ALLOCATOR_BUDDY, POOL, mixed, sizeof mixed / sizeof mixed[0]);
    fill_random(out, ALLOCATOR_POW2, POOL, 42);
    fill_random(out, ALLOCATOR_BUDDY, POOL, 42);
}

int main(void)
{
    enum { POOL = 1 << 23, REPS = 5 };
    FILE *out = fopen("results.txt", "w");
    if (!out) {
        perror("results.txt");
        return 1;
    }

    bench_batch(out, ALLOCATOR_POW2, POOL, 24, 100000, 40, REPS);
    bench_batch(out, ALLOCATOR_BUDDY, POOL, 24, 100000, 40, REPS);
    bench_batch(out, ALLOCATOR_POW2, POOL, 100, 40000, 40, REPS);
    bench_batch(out, ALLOCATOR_BUDDY, POOL, 100, 40000, 40, REPS);
    bench_batch(out, ALLOCATOR_POW2, POOL, 1000, 5000, 80, REPS);
    bench_batch(out, ALLOCATOR_BUDDY, POOL, 1000, 5000, 80, REPS);

    bench_pingpong(out, ALLOCATOR_POW2, POOL, 24, 1000000, REPS);
    bench_pingpong(out, ALLOCATOR_BUDDY, POOL, 24, 1000000, REPS);

    bench_churn(out, ALLOCATOR_POW2, POOL, 64, 20000, 1000000, REPS);
    bench_churn(out, ALLOCATOR_BUDDY, POOL, 64, 20000, 1000000, REPS);

    util_fixed(out);
    fclose(out);
    return 0;
}
