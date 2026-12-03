#include "vpad_mem_pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(128)));

int main(void)
{
    VpadMemPool pool;
    void *a, *b, *c, *d;
    size_t initial;
    unsigned int i;

    assert(vpad_pool_init(&pool, memory, sizeof(memory)) == 0);
    assert(vpad_pool_validate(&pool) == 0);

    initial = vpad_pool_available(&pool);
    assert(initial == sizeof(memory) - 128);
    puts("PASS: pool initialization");

    a = vpad_pool_alloc(&pool, 128, 1000);
    b = vpad_pool_alloc(&pool, 64, 2000);
    c = vpad_pool_alloc(&pool, 8, 3000);

    assert(a && b && c);
    assert(((uintptr_t)a & 127) == 0);
    assert(((uintptr_t)b & 127) == 0);
    assert(((uintptr_t)c & 127) == 0);
    assert(pool.active_allocations == 3);
    assert(vpad_pool_validate(&pool) == 0);
    puts("PASS: allocation and alignment");

    memset(a, 0x11, 1000);
    memset(b, 0x22, 2000);
    memset(c, 0x33, 3000);

    for(i = 0; i < 1000; i++)
        assert(((unsigned char *)a)[i] == 0x11);
    for(i = 0; i < 2000; i++)
        assert(((unsigned char *)b)[i] == 0x22);
    for(i = 0; i < 3000; i++)
        assert(((unsigned char *)c)[i] == 0x33);

    puts("PASS: allocation data integrity");

    vpad_pool_free(&pool, b);
    d = vpad_pool_alloc(&pool, 128, 1500);
    assert(d == b);
    assert(vpad_pool_validate(&pool) == 0);
    puts("PASS: first-fit block reuse");

    vpad_pool_free(&pool, a);
    vpad_pool_free(&pool, c);
    vpad_pool_free(&pool, d);

    assert(pool.used == 0);
    assert(pool.active_allocations == 0);
    assert(vpad_pool_available(&pool) == initial);
    assert(vpad_pool_largest_free(&pool) == initial);
    assert(vpad_pool_validate(&pool) == 0);
    puts("PASS: complete block coalescing");

    a = vpad_pool_alloc(&pool, 128, (int32_t)initial);
    assert(a != NULL);
    assert(vpad_pool_available(&pool) == 0);
    assert(vpad_pool_alloc(&pool, 128, 128) == NULL);
    assert(vpad_pool_validate(&pool) == 0);
    vpad_pool_free(&pool, a);
    puts("PASS: pool exhaustion and recovery");

    assert(vpad_pool_alloc(&pool, 256, 128) == NULL);
    assert(vpad_pool_alloc(&pool, 3, 128) == NULL);
    assert(vpad_pool_alloc(&pool, 128, 0) == NULL);
    assert(vpad_pool_alloc(&pool, 128, -1) == NULL);
    puts("PASS: invalid allocation requests");

    a = vpad_pool_alloc(&pool, 128, 1024);
    assert(a != NULL);
    vpad_pool_free(&pool, (unsigned char *)a + 1);
    vpad_pool_free(&pool, a);
    vpad_pool_free(&pool, a);
    vpad_pool_free(&pool, NULL);

    assert(pool.invalid_frees == 2);
    assert(vpad_pool_validate(&pool) == 0);
    puts("PASS: invalid and duplicate frees");

    for(i = 0; i < 10000; i++)
    {
        a = vpad_pool_alloc(&pool, 128, 128 + i % 4096);
        b = vpad_pool_alloc(&pool, 128, 256 + i % 8192);

        assert(a && b);

        vpad_pool_free(&pool, a);
        vpad_pool_free(&pool, b);

        assert(vpad_pool_validate(&pool) == 0);
        assert(vpad_pool_available(&pool) == initial);
    }

    puts("PASS: 10000 repeated allocation cycles");

    printf("Pool capacity:       %lu bytes\n",
           (unsigned long)pool.capacity);
    printf("Available payload:   %lu bytes\n",
           (unsigned long)vpad_pool_available(&pool));
    printf("Peak allocated:      %lu bytes\n",
           (unsigned long)pool.peak_used);
    printf("Total allocations:   %u\n",
           (unsigned int)pool.total_allocations);
    printf("Failed allocations:  %u\n",
           (unsigned int)pool.failed_allocations);
    printf("Invalid frees:       %u\n",
           (unsigned int)pool.invalid_frees);
    printf("Active allocations:  %u\n",
           (unsigned int)pool.active_allocations);

    puts("ALL MEMORY POOL TESTS PASSED");

    return 0;
}
