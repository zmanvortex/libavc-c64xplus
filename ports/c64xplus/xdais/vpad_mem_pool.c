#include "vpad_mem_pool.h"
#include <string.h>

struct VpadPoolBlock
{
    size_t size;
    unsigned int is_free;
    VpadPoolBlock *next;
    VpadPoolBlock *prev;
};

typedef char VpadPoolHeaderSizeCheck[
    sizeof(VpadPoolBlock) <= VPAD_POOL_ALIGNMENT ? 1 : -1
];

#define BLOCK_HEADER_SIZE ((size_t)VPAD_POOL_ALIGNMENT)
#define ALIGN_MASK ((size_t)VPAD_POOL_ALIGNMENT - 1U)

static size_t align_up(size_t size)
{
    return (size + ALIGN_MASK) & ~ALIGN_MASK;
}

static void *block_payload(VpadPoolBlock *block)
{
    return (unsigned char *)block + BLOCK_HEADER_SIZE;
}

int vpad_pool_init(VpadMemPool *pool, void *memory, size_t size)
{
    VpadPoolBlock *block;

    if(pool == NULL || memory == NULL)
        return -1;

    if(((uintptr_t)memory & ALIGN_MASK) != 0)
        return -1;

    size &= ~ALIGN_MASK;

    if(size < BLOCK_HEADER_SIZE + VPAD_POOL_ALIGNMENT)
        return -1;

    memset(pool, 0, sizeof(*pool));

    pool->base = memory;
    pool->capacity = size;

    block = (VpadPoolBlock *)memory;
    block->size = size - BLOCK_HEADER_SIZE;
    block->is_free = 1;
    block->next = NULL;
    block->prev = NULL;

    pool->first = block;

    return 0;
}

void *vpad_pool_alloc(void *context, int32_t alignment, int32_t size)
{
    VpadMemPool *pool = (VpadMemPool *)context;
    VpadPoolBlock *block;
    size_t required;

    if(pool == NULL)
        return NULL;

    if(size <= 0 || alignment <= 0 ||
       alignment > (int32_t)VPAD_POOL_ALIGNMENT ||
       (alignment & (alignment - 1)) != 0)
    {
        pool->failed_allocations++;
        return NULL;
    }

    if((size_t)size > pool->capacity)
    {
        pool->failed_allocations++;
        return NULL;
    }

    required = align_up((size_t)size);

    for(block = pool->first; block != NULL; block = block->next)
    {
        if(!block->is_free || block->size < required)
            continue;

        if(block->size - required >=
           BLOCK_HEADER_SIZE + VPAD_POOL_ALIGNMENT)
        {
            VpadPoolBlock *split;

            split = (VpadPoolBlock *)
                ((unsigned char *)block_payload(block) + required);

            split->size = block->size - required - BLOCK_HEADER_SIZE;
            split->is_free = 1;
            split->next = block->next;
            split->prev = block;

            if(split->next != NULL)
                split->next->prev = split;

            block->next = split;
            block->size = required;
        }

        block->is_free = 0;

        pool->used += block->size;
        pool->active_allocations++;
        pool->total_allocations++;

        if(pool->used > pool->peak_used)
            pool->peak_used = pool->used;

        return block_payload(block);
    }

    pool->failed_allocations++;
    return NULL;
}

static void merge_next(VpadPoolBlock *block)
{
    VpadPoolBlock *next = block->next;

    if(next == NULL || !next->is_free)
        return;

    block->size += BLOCK_HEADER_SIZE + next->size;
    block->next = next->next;

    if(block->next != NULL)
        block->next->prev = block;
}

void vpad_pool_free(void *context, void *ptr)
{
    VpadMemPool *pool = (VpadMemPool *)context;
    VpadPoolBlock *block;

    if(pool == NULL || ptr == NULL)
        return;

    for(block = pool->first; block != NULL; block = block->next)
    {
        if(block_payload(block) == ptr)
            break;
    }

    if(block == NULL || block->is_free)
    {
        pool->invalid_frees++;
        return;
    }

    pool->used -= block->size;
    pool->active_allocations--;
    block->is_free = 1;

    merge_next(block);

    if(block->prev != NULL && block->prev->is_free)
        merge_next(block->prev);
}

size_t vpad_pool_available(const VpadMemPool *pool)
{
    const VpadPoolBlock *block;
    size_t available = 0;

    if(pool == NULL)
        return 0;

    for(block = pool->first; block != NULL; block = block->next)
    {
        if(block->is_free)
            available += block->size;
    }

    return available;
}

size_t vpad_pool_largest_free(const VpadMemPool *pool)
{
    const VpadPoolBlock *block;
    size_t largest = 0;

    if(pool == NULL)
        return 0;

    for(block = pool->first; block != NULL; block = block->next)
    {
        if(block->is_free && block->size > largest)
            largest = block->size;
    }

    return largest;
}

int vpad_pool_validate(const VpadMemPool *pool)
{
    const VpadPoolBlock *block;
    const VpadPoolBlock *prev = NULL;
    size_t accounted = 0;
    size_t used = 0;
    uint32_t active = 0;

    if(pool == NULL || pool->base == NULL ||
       pool->first != pool->base)
        return -1;

    for(block = pool->first; block != NULL; block = block->next)
    {
        if(accounted > pool->capacity ||
           pool->capacity - accounted < BLOCK_HEADER_SIZE)
            return -1;

        if((const unsigned char *)block !=
           (const unsigned char *)pool->base + accounted)
            return -1;

        if(block->prev != prev)
            return -1;

        if(block->size < VPAD_POOL_ALIGNMENT ||
           (block->size & ALIGN_MASK) != 0 ||
           block->is_free > 1)
            return -1;

        if(block->size >
           pool->capacity - accounted - BLOCK_HEADER_SIZE)
            return -1;

        accounted += BLOCK_HEADER_SIZE + block->size;

        if(!block->is_free)
        {
            used += block->size;
            active++;
        }
        else if(prev != NULL && prev->is_free)
        {
            return -1;
        }

        prev = block;
    }

    if(accounted != pool->capacity ||
       used != pool->used ||
       active != pool->active_allocations ||
       pool->peak_used < pool->used)
        return -1;

    return 0;
}
