#ifndef VPAD_MEM_POOL_H
#define VPAD_MEM_POOL_H

#include <stddef.h>
#include <stdint.h>

#define VPAD_POOL_ALIGNMENT 128U
#define VPAD_POOL_DEFAULT_SIZE (8U * 1024U * 1024U)

typedef struct VpadPoolBlock VpadPoolBlock;

typedef struct
{
    void *base;
    size_t capacity;

    VpadPoolBlock *first;

    size_t used;
    size_t peak_used;

    uint32_t active_allocations;
    uint32_t total_allocations;
    uint32_t failed_allocations;
    uint32_t invalid_frees;

} VpadMemPool;

int vpad_pool_init(VpadMemPool *pool, void *memory, size_t size);

void *vpad_pool_alloc(void *context, int32_t alignment, int32_t size);

void vpad_pool_free(void *context, void *ptr);

size_t vpad_pool_available(const VpadMemPool *pool);

size_t vpad_pool_largest_free(const VpadMemPool *pool);

int vpad_pool_validate(const VpadMemPool *pool);

#endif
