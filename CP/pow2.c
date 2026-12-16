#include "alloc_internal.h"

/* Блоки размера 2^k. Свободные блоки лежат в своём списке и не склеиваются.
   Если списка нужного размера нет, кусок отрезается от хвоста пула. */

static void *pow2_alloc(Allocator *a, size_t block_size)
{
    unsigned k;
    size_t bytes;
    void *block;

    if (!request_order(a, block_size, &k))
        return NULL;
    bytes = order_bytes(k);
    block = list_pop(a, k);
    if (block) {
        a->free_list_bytes -= bytes;
    } else if (a->bump > a->pool_size || bytes > a->pool_size - a->bump) {
        a->failed_alloc++;
        return NULL;
    } else {
        block = a->base + a->bump;
        a->bump += bytes;
    }
    give_block(a, block, k);
    return block;
}

static void *pow2_free(Allocator *a, void *block)
{
    unsigned order;
    int is_free;
    size_t bytes;

    if (!block_info(a, block, &order, &is_free) || is_free)
        return NULL;

    bytes = order_bytes(order);
    set_state(a, block, order, 1);
    list_push(a, order, block);
    a->reserved_live -= bytes;
    a->free_list_bytes += bytes;
    a->free_ok++;
    return block;
}

Allocator *createPow2Allocator(void *realMemory, size_t memory_size)
{
    return allocator_new(realMemory, memory_size, ALLOCATOR_POW2,
                         "блоки 2^n", pow2_alloc, pow2_free);
}
