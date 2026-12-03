#include "vpad_mem_pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SLOT_COUNT 256
#define ITERATIONS 100000

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(128)));

typedef struct
{
    unsigned char *ptr;
    uint32_t size;
    unsigned char pattern;
} Slot;

static Slot slots[SLOT_COUNT];
static uint32_t rng = 0x12345678U;

static uint32_t random32(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void check_slot(const Slot *slot)
{
    uint32_t i;

    for(i = 0; i < slot->size; i++)
        assert(slot->ptr[i] == slot->pattern);
}

int main(void)
{
    VpadMemPool pool;
    uint32_t i;
    size_t initial;

    assert(vpad_pool_init(&pool, memory, sizeof(memory)) == 0);
    initial = vpad_pool_available(&pool);

    for(i = 0; i < ITERATIONS; i++)
    {
        uint32_t index = random32() % SLOT_COUNT;
        Slot *slot = &slots[index];

        if(slot->ptr != NULL)
        {
            check_slot(slot);
            vpad_pool_free(&pool, slot->ptr);
            slot->ptr = NULL;
        }
        else
        {
            uint32_t alignment = 1U << (random32() % 8);
            slot->size = 1U + random32() % 131072U;
            slot->pattern = (unsigned char)random32();

            slot->ptr = vpad_pool_alloc(&pool, alignment, slot->size);

            if(slot->ptr != NULL)
            {
                assert(((uintptr_t)slot->ptr & 127U) == 0);
                memset(slot->ptr, slot->pattern, slot->size);
            }
        }

        assert(vpad_pool_validate(&pool) == 0);
    }

    for(i = 0; i < SLOT_COUNT; i++)
    {
        if(slots[i].ptr != NULL)
        {
            check_slot(&slots[i]);
            vpad_pool_free(&pool, slots[i].ptr);
        }
    }

    assert(vpad_pool_validate(&pool) == 0);
    assert(pool.active_allocations == 0);
    assert(pool.used == 0);
    assert(pool.invalid_frees == 0);
    assert(vpad_pool_available(&pool) == initial);
    assert(vpad_pool_largest_free(&pool) == initial);

    printf("Randomized operations: %u\n", ITERATIONS);
    printf("Total allocations:     %u\n", pool.total_allocations);
    printf("Failed allocations:    %u\n", pool.failed_allocations);
    printf("Peak allocated:        %lu bytes\n",
           (unsigned long)pool.peak_used);
    printf("Available payload:     %lu bytes\n",
           (unsigned long)vpad_pool_available(&pool));
    printf("Active allocations:    %u\n", pool.active_allocations);
    printf("Invalid frees:         %u\n", pool.invalid_frees);

    puts("ALL RANDOMIZED STRESS TESTS PASSED");

    return 0;
}
