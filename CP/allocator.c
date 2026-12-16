#include "alloc_internal.h"

#include <stdlib.h>
#include <string.h>

Allocator *createPow2Allocator(void *realMemory, size_t memory_size);
Allocator *createBuddyAllocator(void *realMemory, size_t memory_size);

Allocator *allocator_new(void *realMemory, size_t memory_size, int kind, const char *name,
                         void *(*alloc_fn)(Allocator *, size_t),
                         void *(*free_fn)(Allocator *, void *))
{
    Allocator *a;
    unsigned max_order;
    size_t managed, slots;

    if (!realMemory || !alloc_fn || !free_fn)
        return NULL;
    if (memory_size < MIN_BLOCK)
        return NULL;

    max_order = floor_log2(memory_size);
    if (max_order < MIN_ORDER || max_order > MAX_ORDER)
        return NULL;
    /* Оба алгоритма получают наибольший префикс степени двойки.
       Иначе у двойников и у блоков 2^n был бы разный размер пула. */
    managed = order_bytes(max_order);
    slots = managed / MIN_BLOCK;

    a = calloc(1, sizeof(*a));
    if (!a)
        return NULL;
    a->state = calloc(slots, 1);
    if (!a->state) {
        free(a);
        return NULL;
    }

    a->alloc_fn = alloc_fn;
    a->free_fn = free_fn;
    a->name = name;
    a->kind = kind;
    a->base = realMemory;
    a->pool_size = managed;
    a->max_order = max_order;
    return a;
}

Allocator *createMemoryAllocator(void *realMemory, size_t memory_size, int kind)
{
    if (kind == ALLOCATOR_POW2)
        return createPow2Allocator(realMemory, memory_size);
    if (kind == ALLOCATOR_BUDDY)
        return createBuddyAllocator(realMemory, memory_size);
    return NULL;
}

void *alloc(Allocator *allocator, size_t block_size)
{
    if (!allocator)
        return NULL;
    return allocator->alloc_fn(allocator, block_size);
}

void *freeBlock(Allocator *allocator, void *block)
{
    if (!allocator || !block)
        return NULL;
    return allocator->free_fn(allocator, block);
}

void destroyMemoryAllocator(Allocator *allocator)
{
    if (!allocator)
        return;
    free(allocator->state);
    free(allocator);
}

void allocatorGetStats(const Allocator *allocator, AllocatorStats *out)
{
    size_t tail;

    if (!out)
        return;
    memset(out, 0, sizeof(*out));
    if (!allocator)
        return;

    if (allocator->kind == ALLOCATOR_POW2)
        tail = allocator->pool_size - allocator->bump;
    else
        tail = 0;

    out->name = allocator->name;
    out->pool_size = allocator->pool_size;
    out->reserved_live = allocator->reserved_live;
    out->free_list_bytes = allocator->free_list_bytes;
    out->tail_bytes = tail;
    out->alloc_ok = allocator->alloc_ok;
    out->free_ok = allocator->free_ok;
    out->failed_alloc = allocator->failed_alloc;
    out->splits = allocator->splits;
    out->merges = allocator->merges;
}

size_t blockSize(const Allocator *allocator, void *block)
{
    unsigned order;
    int is_free;

    if (!allocator || !block_info(allocator, block, &order, &is_free) || is_free)
        return 0;
    return order_bytes(order);
}
