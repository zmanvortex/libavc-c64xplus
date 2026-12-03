#include <stdio.h>
#include <stdlib.h>
#include "vpad_libavc.h"

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;

static void print_pool(const VpadMemPool *pool)
{
    printf("Pool capacity:       %zu bytes\n", pool->capacity);
    printf("Memory used:         %zu bytes\n", pool->used);
    printf("Peak memory used:    %zu bytes\n", pool->peak_used);
    printf("Memory available:    %zu bytes\n",
           vpad_pool_available(pool));
    printf("Largest free block:  %zu bytes\n",
           vpad_pool_largest_free(pool));
    printf("Active allocations:  %u\n", pool->active_allocations);
    printf("Total allocations:   %u\n", pool->total_allocations);
    printf("Failed allocations:  %u\n", pool->failed_allocations);
    printf("Invalid frees:       %u\n", pool->invalid_frees);
    printf("Pool validation:     %d\n", vpad_pool_validate(pool));
}

int main(void)
{
    int result;

    printf("Pointer size: %zu bytes\n", sizeof(void *));

    printf("\n=== CREATE ===\n");

    result = vpad_libavc_create(&decoder, memory, sizeof(memory));

    printf("CREATE result: %d\n", result);
    printf("Decoder error: 0x%08x\n", decoder.last_error);
    printf("Decoder handle: %p\n", (void *)decoder.handle);

    print_pool(&decoder.pool);

    if(result != 0)
        return EXIT_FAILURE;

    printf("\n=== DELETE ===\n");

    result = vpad_libavc_destroy(&decoder);

    printf("DELETE result: %d\n", result);
    printf("Decoder error: 0x%08x\n", decoder.last_error);
    printf("Decoder handle: %p\n", (void *)decoder.handle);

    print_pool(&decoder.pool);

    if(result != 0)
        return EXIT_FAILURE;

    printf("\nPASS: Decoder lifecycle completed successfully\n");

    return EXIT_SUCCESS;
}
