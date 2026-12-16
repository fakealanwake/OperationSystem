#include "allocator.h"

#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

static int failed;

static void expect(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s\n", msg);
        failed = 1;
    }
}

static void *pool_get(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return NULL;
    memset(p, 0, size);
    return p;
}

static void check_sum(Allocator *a, const char *msg)
{
    AllocatorStats st;
    allocatorGetStats(a, &st);
    expect(st.reserved_live + st.free_list_bytes + st.tail_bytes == st.pool_size, msg);
}

static int open_pair(size_t n, void **mem_b, void **mem_p, Allocator **buddy, Allocator **pow2)
{
    *mem_b = pool_get(n);
    *mem_p = pool_get(n);
    *buddy = createMemoryAllocator(*mem_b, n, ALLOCATOR_BUDDY);
    *pow2 = createMemoryAllocator(*mem_p, n, ALLOCATOR_POW2);
    return *buddy && *pow2;
}

static void close_pair(size_t n, void *mem_b, void *mem_p, Allocator *buddy, Allocator *pow2)
{
    destroyMemoryAllocator(buddy);
    destroyMemoryAllocator(pow2);
    munmap(mem_b, n);
    munmap(mem_p, n);
}

/* Одинаковые блоки по 16 байт в оба аллокатора. Возвращает, сколько пар легло. */
static size_t fill16(Allocator *buddy, Allocator *pow2, void **bptr, void **pptr, size_t max)
{
    size_t n = 0;
    while (n < max) {
        bptr[n] = alloc(buddy, 16);
        pptr[n] = alloc(pow2, 16);
        if (!bptr[n] || !pptr[n])
            break;
        n++;
    }
    return n;
}

static void free_step(Allocator *buddy, Allocator *pow2, void **bptr, void **pptr,
                      size_t n, size_t from, size_t step)
{
    size_t i;
    for (i = from; i < n; i += step) {
        freeBlock(buddy, bptr[i]);
        freeBlock(pow2, pptr[i]);
    }
}

static void test_reject(int kind)
{
    enum { N = 1 << 16 };
    void *mem = pool_get(N);
    Allocator *a = createMemoryAllocator(mem, N, kind);

    expect(a && !alloc(NULL, 16) && !alloc(a, 0), "bad alloc");
    expect(!freeBlock(a, NULL) && !freeBlock(NULL, mem), "bad free");
    expect(!createMemoryAllocator(NULL, N, kind), "null memory");
    expect(!createMemoryAllocator(mem, 8, kind) && !createMemoryAllocator(mem, N, 99), "bad create");
    destroyMemoryAllocator(a);
    munmap(mem, N);
}

static void test_write_and_free(int kind)
{
    enum { N = 1 << 20 };
    size_t sizes[] = {1, 16, 17, 31, 32, 100, 128, 1000, 4096};
    void *ptrs[sizeof sizes / sizeof sizes[0]];
    void *mem = pool_get(N);
    Allocator *a = createMemoryAllocator(mem, N, kind);
    size_t i, n = sizeof sizes / sizeof sizes[0];

    for (i = 0; i < n; i++) {
        unsigned char *p = alloc(a, sizes[i]);
        size_t got = blockSize(a, p);
        expect(p && got >= sizes[i] && (got & (got - 1)) == 0, "alloc size");
        memset(p, (int)(0xA0 + i), got);
        ptrs[i] = p;
    }
    for (i = 0; i < n; i++) {
        unsigned char *p = ptrs[i];
        size_t got = blockSize(a, p), k;
        for (k = 0; k < got; k++)
            expect(p[k] == (unsigned char)(0xA0 + i), "pattern");
    }
    for (i = 0; i < n; i++)
        expect(freeBlock(a, ptrs[i]) == ptrs[i], "free");
    expect(!freeBlock(a, ptrs[0]) && !freeBlock(a, (char *)mem + 1), "bad free");
    check_sum(a, "sum after free");
    destroyMemoryAllocator(a);
    munmap(mem, N);
}

static void test_no_overlap(int kind)
{
    enum { N = 1 << 20, COUNT = 200 };
    void *ptrs[COUNT];
    size_t bytes[COUNT];
    void *mem = pool_get(N);
    Allocator *a = createMemoryAllocator(mem, N, kind);
    int i, j;

    for (i = 0; i < COUNT; i++) {
        ptrs[i] = alloc(a, (size_t)(8 + (i * 37) % 300));
        bytes[i] = blockSize(a, ptrs[i]);
        expect(ptrs[i] != NULL, "overlap alloc");
        memset(ptrs[i], 0x5C, bytes[i]);
    }
    for (i = 0; i < COUNT; i++)
        for (j = i + 1; j < COUNT; j++)
            expect((char *)ptrs[i] + bytes[i] <= (char *)ptrs[j] ||
                   (char *)ptrs[j] + bytes[j] <= (char *)ptrs[i], "ranges overlap");
    check_sum(a, "sum full");
    for (i = 0; i < COUNT; i += 2)
        freeBlock(a, ptrs[i]);
    check_sum(a, "sum half");
    for (i = 1; i < COUNT; i += 2)
        freeBlock(a, ptrs[i]);
    check_sum(a, "sum empty");
    destroyMemoryAllocator(a);
    munmap(mem, N);
}

static void test_buddy_roundtrip(void)
{
    enum { N = 256 };
    void *mem = pool_get(N);
    Allocator *a = createMemoryAllocator(mem, N, ALLOCATOR_BUDDY);
    AllocatorStats st;
    void *p = alloc(a, 16);

    expect(p == mem && blockSize(a, p) == 16, "first block");
    allocatorGetStats(a, &st);
    expect(st.splits == 4, "256 splits down to 16");
    expect(freeBlock(a, p) == p, "free");
    allocatorGetStats(a, &st);
    expect(st.merges == 4 && !st.reserved_live && st.free_list_bytes == N, "merged back");
    check_sum(a, "roundtrip");
    destroyMemoryAllocator(a);
    munmap(mem, N);
}

static void test_coalesce(void)
{
    enum { N = 1 << 18, MAXB = N / 16 };
    void *bptr[MAXB], *pptr[MAXB], *mem_b, *mem_p, *big_b, *big_p;
    Allocator *buddy, *pow2;
    size_t n;

    expect(open_pair(N, &mem_b, &mem_p, &buddy, &pow2), "open coalesce");
    n = fill16(buddy, pow2, bptr, pptr, MAXB);
    expect(n == MAXB, "pool packed with 16-byte blocks");
    free_step(buddy, pow2, bptr, pptr, n, 0, 1);
    check_sum(buddy, "buddy free all");
    check_sum(pow2, "pow2 free all");

    big_b = alloc(buddy, N / 2);
    big_p = alloc(pow2, N / 2);
    expect(big_b && !big_p && alloc(pow2, 16), "only buddy rebuilds a large block");
    freeBlock(buddy, big_b);
    check_sum(buddy, "buddy after large");
    check_sum(pow2, "pow2 after large");
    close_pair(N, mem_b, mem_p, buddy, pow2);
}

static void test_checkerboard(void)
{
    enum { N = 1 << 16, MAXB = N / 16 };
    void *bptr[MAXB], *pptr[MAXB], *mem_b, *mem_p;
    Allocator *buddy, *pow2;
    size_t n;

    expect(open_pair(N, &mem_b, &mem_p, &buddy, &pow2), "open board");
    n = fill16(buddy, pow2, bptr, pptr, MAXB);
    free_step(buddy, pow2, bptr, pptr, n, 0, 2);
    expect(!alloc(buddy, 32) && !alloc(pow2, 32), "checkerboard blocks 32");
    free_step(buddy, pow2, bptr, pptr, n, 1, 2);
    expect(alloc(buddy, 32) && !alloc(pow2, 32), "buddy merges, pow2 does not");
    close_pair(N, mem_b, mem_p, buddy, pow2);
}

int main(void)
{
    test_reject(ALLOCATOR_POW2);
    test_reject(ALLOCATOR_BUDDY);
    test_write_and_free(ALLOCATOR_POW2);
    test_write_and_free(ALLOCATOR_BUDDY);
    test_no_overlap(ALLOCATOR_POW2);
    test_no_overlap(ALLOCATOR_BUDDY);
    test_buddy_roundtrip();
    test_coalesce();
    test_checkerboard();
    if (failed) {
        fprintf(stderr, "FAILED\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
