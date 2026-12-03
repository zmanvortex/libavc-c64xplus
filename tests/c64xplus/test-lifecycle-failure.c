#include <stdio.h>
#include <stdlib.h>
#include "vpad_libavc.h"

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;

int main(void)
{
    size_t capacity;
    unsigned int failures = 0;
    unsigned int successes = 0;
    unsigned int max_partial = 0;
    size_t first_success = 0;
    int result;

    for(capacity = 256;
        capacity <= 700 * 1024;
        capacity += VPAD_POOL_ALIGNMENT)
    {
        result = vpad_libavc_create(&decoder, memory, capacity);

        if(result == 0)
        {
            if(first_success == 0)
            {
                first_success = capacity;
                printf("First successful CREATE: %zu bytes\n",
                       capacity);
            }

            successes++;
            result = vpad_libavc_destroy(&decoder);

            if(result != 0)
            {
                printf("FAIL: DELETE at capacity %zu, result=%d\n",
                       capacity, result);
                return EXIT_FAILURE;
            }
        }
        else
        {
            failures++;

            if(decoder.pool.total_allocations > max_partial)
                max_partial = decoder.pool.total_allocations;

            if(result != -1 ||
               decoder.pool.failed_allocations == 0)
            {
                printf("FAIL: Unexpected CREATE result at %zu bytes\n",
                       capacity);
                printf("Result: %d, error: 0x%08x\n",
                       result, decoder.last_error);
                printf("Active allocations: %u\n",
                       decoder.pool.active_allocations);
                printf("Invalid frees: %u\n",
                       decoder.pool.invalid_frees);
                return EXIT_FAILURE;
            }
        }

        if(decoder.handle != NULL ||
           decoder.pool.used != 0 ||
           decoder.pool.active_allocations != 0 ||
           decoder.pool.invalid_frees != 0 ||
           vpad_pool_available(&decoder.pool) !=
               capacity - VPAD_POOL_ALIGNMENT ||
           vpad_pool_validate(&decoder.pool) != 0)
        {
            printf("FAIL: Pool integrity at capacity %zu\n",
                   capacity);
            printf("Active allocations: %u\n",
                   decoder.pool.active_allocations);
            printf("Invalid frees: %u\n",
                   decoder.pool.invalid_frees);
            return EXIT_FAILURE;
        }

        if(capacity % (64 * 1024) == 0)
            printf("Tested pool capacity: %zu bytes\n", capacity);
    }

    printf("\nAllocation failure cases: %u\n", failures);
    printf("Successful lifecycle cases: %u\n", successes);
    printf("Maximum partial allocations: %u\n", max_partial);
    printf("Minimum successful pool: %zu bytes\n", first_success);

    if(failures == 0 || successes == 0 || max_partial != 30)
    {
        printf("FAIL: Incomplete test coverage\n");
        return EXIT_FAILURE;
    }

    printf("PASS: Allocation failure recovery\n");

    return EXIT_SUCCESS;
}
