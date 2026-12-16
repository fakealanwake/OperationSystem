#ifndef ALLOC_INTERNAL_H
#define ALLOC_INTERNAL_H

#include "allocator.h"

#include <stdint.h>

/* В свободном блоке лежат две ссылки списка, поэтому блок не меньше 16 байт. */
#define MIN_BLOCK 16u
#define MIN_ORDER 4u
#define MAX_ORDER 31u

typedef struct FreeNode {
    struct FreeNode *prev;
    struct FreeNode *next;
} FreeNode;

struct Allocator {
    void *(*alloc_fn)(struct Allocator *, size_t);
    void *(*free_fn)(struct Allocator *, void *);
    const char *name;
    int kind;
    char *base;
    size_t pool_size;
    size_t bump;
    unsigned max_order;
    FreeNode *lists[MAX_ORDER + 1];
    uint8_t *state;
    size_t reserved_live;
    size_t free_list_bytes;
    size_t alloc_ok;
    size_t free_ok;
    size_t failed_alloc;
    size_t splits;
    size_t merges;
};

static inline unsigned floor_log2(size_t n)
{
    unsigned k = 0;
    while (n >>= 1)
        k++;
    return k;
}

static inline size_t order_bytes(unsigned order)
{
    return (size_t)1 << order;
}

static inline unsigned ceil_log2(size_t n)
{
    unsigned k = floor_log2(n);
    return n > order_bytes(k) ? k + 1 : k;
}

static inline unsigned order_for_request(size_t block_size)
{
    size_t need = block_size < MIN_BLOCK ? MIN_BLOCK : block_size;
    unsigned k = ceil_log2(need);
    return k < MIN_ORDER ? MIN_ORDER : k;
}

static inline size_t block_index(const Allocator *a, const void *p)
{
    return (size_t)((const char *)p - a->base) / MIN_BLOCK;
}

static inline void clear_state(Allocator *a, const void *p)
{
    a->state[block_index(a, p)] = 0;
}

static inline void set_state(Allocator *a, const void *p, unsigned order, int is_free)
{
    a->state[block_index(a, p)] = (uint8_t)((order << 1) | (is_free ? 1 : 0));
}

static inline int block_info(const Allocator *a, const void *p, unsigned *order, int *is_free)
{
    size_t off;
    uint8_t st;

    if (!p || (const char *)p < a->base)
        return 0;
    off = (size_t)((const char *)p - a->base);
    if (off >= a->pool_size || off % MIN_BLOCK)
        return 0;
    st = a->state[off / MIN_BLOCK];
    if (!st)
        return 0;
    *order = st >> 1;
    *is_free = st & 1;
    if (*order < MIN_ORDER || *order > a->max_order)
        return 0;
    return off + order_bytes(*order) <= a->pool_size;
}

static inline void list_push(Allocator *a, unsigned order, void *block)
{
    FreeNode *node = block;
    node->prev = NULL;
    node->next = a->lists[order];
    if (node->next)
        node->next->prev = node;
    a->lists[order] = node;
}

static inline void list_unlink(Allocator *a, unsigned order, void *block)
{
    FreeNode *node = block;
    if (node->prev)
        node->prev->next = node->next;
    else
        a->lists[order] = node->next;
    if (node->next)
        node->next->prev = node->prev;
}

static inline void *list_pop(Allocator *a, unsigned order)
{
    void *node = a->lists[order];
    if (node)
        list_unlink(a, order, node);
    return node;
}

/* 0 — запрос пустой или больше пула. Иначе k — порядок блока 2^k. */
static inline int request_order(Allocator *a, size_t block_size, unsigned *k)
{
    if (!block_size || (*k = order_for_request(block_size)) > a->max_order) {
        a->failed_alloc++;
        return 0;
    }
    return 1;
}

static inline void give_block(Allocator *a, void *block, unsigned order)
{
    set_state(a, block, order, 0);
    a->reserved_live += order_bytes(order);
    a->alloc_ok++;
}

Allocator *allocator_new(void *realMemory, size_t memory_size, int kind, const char *name,
                         void *(*alloc_fn)(Allocator *, size_t),
                         void *(*free_fn)(Allocator *, void *));

#endif
