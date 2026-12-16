#include "alloc_internal.h"

/* Алгоритм двойников. Блок 2^k разрезается пополам, половинки — близнецы.
   При освобождении близнец склеивается с соседом, если тот свободен и того же размера.
   Адрес близнеца: смещение XOR размер. */

static void *buddy_alloc(Allocator *a, size_t block_size)
{
    unsigned k, j;
    size_t bytes;
    void *block;

    if (!request_order(a, block_size, &k))
        return NULL;

    j = k;
    while (j <= a->max_order && a->lists[j] == NULL)
        j++;
    if (j > a->max_order) {
        a->failed_alloc++;
        return NULL;
    }

    block = list_pop(a, j);
    bytes = order_bytes(j);
    a->free_list_bytes -= bytes;

    while (j > k) {
        void *right;
        size_t half;

        j--;
        half = order_bytes(j);
        right = (char *)block + half;
        /* Левую половину держим у себя, в список её не кладём. */
        set_state(a, block, j, 0);
        set_state(a, right, j, 1);
        list_push(a, j, right);
        a->free_list_bytes += half;
        a->splits++;
    }

    give_block(a, block, k);
    return block;
}

static void *buddy_free(Allocator *a, void *block)
{
    void *original = block;
    unsigned order;
    int is_free;
    size_t bytes;

    if (!block_info(a, block, &order, &is_free) || is_free)
        return NULL;

    bytes = order_bytes(order);
    a->reserved_live -= bytes;
    /* Пока блок в руках, он не в списке и не помечен свободным. */
    set_state(a, block, order, 0);

    while (order < a->max_order) {
        size_t sz = order_bytes(order);
        size_t off = (size_t)((char *)block - a->base);
        size_t buddy_off = off ^ sz;
        void *buddy = a->base + buddy_off;
        unsigned buddy_order;
        int buddy_free;
        void *right;

        if (buddy_off + sz > a->pool_size)
            break;
        if (!block_info(a, buddy, &buddy_order, &buddy_free))
            break;
        if (!buddy_free || buddy_order != order)
            break;

        list_unlink(a, order, buddy);
        a->free_list_bytes -= sz;
        if (buddy_off < off) {
            right = block;
            block = buddy;
        } else {
            right = buddy;
        }
        clear_state(a, right);
        order++;
        set_state(a, block, order, 0);
        a->merges++;
    }

    set_state(a, block, order, 1);
    list_push(a, order, block);
    a->free_list_bytes += order_bytes(order);
    a->free_ok++;
    /* Склейка сдвигает указатель на левого близнеца. Снаружи возвращаем
       тот адрес, который передали в freeBlock. */
    return original;
}

Allocator *createBuddyAllocator(void *realMemory, size_t memory_size)
{
    Allocator *a;

    a = allocator_new(realMemory, memory_size, ALLOCATOR_BUDDY,
                      "двойники", buddy_alloc, buddy_free);
    if (!a)
        return NULL;

    /* Весь пул — один свободный блок максимального порядка. */
    set_state(a, a->base, a->max_order, 1);
    list_push(a, a->max_order, a->base);
    a->free_list_bytes = a->pool_size;
    return a;
}
