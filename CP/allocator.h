#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>

/* Два алгоритма одного интерфейса. free из libc называется иначе,
   поэтому освобождение здесь — freeBlock. */
#define ALLOCATOR_POW2  1
#define ALLOCATOR_BUDDY 2

typedef struct Allocator Allocator;

typedef struct AllocatorStats {
    const char *name;
    size_t pool_size;
    size_t reserved_live;
    size_t free_list_bytes;
    size_t tail_bytes;
    size_t alloc_ok;
    size_t free_ok;
    size_t failed_alloc;
    size_t splits;
    size_t merges;
} AllocatorStats;

/* realMemory — страницы, которые заранее получил вызывающий (mmap).
   Аллокатор сам эту память у ядра не забирает и не отдаёт. */
Allocator *createMemoryAllocator(void *realMemory, size_t memory_size, int kind);

void *alloc(Allocator *allocator, size_t block_size);
void *freeBlock(Allocator *allocator, void *block);

void destroyMemoryAllocator(Allocator *allocator);
void allocatorGetStats(const Allocator *allocator, AllocatorStats *out);
size_t blockSize(const Allocator *allocator, void *block);

#endif
