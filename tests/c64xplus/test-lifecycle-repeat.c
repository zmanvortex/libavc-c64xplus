#include <stdio.h>
#include <stdlib.h>
#include "vpad_libavc.h"

#define TEST_ITERATIONS 1000

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;

int main(void)
{
    unsigned int i;
    int result;
    size_t expected_used = 0;

    for(i = 0; i < TEST_ITERATIONS; i++)
    {
        result = vpad_libavc_create(&decoder,
                                   memory, sizeof(memory));

        if(result != 0)
        {
            printf("FAIL: CREATE iteration %u, result=%d, error=0x%08x\n",
                   i, result, decoder.last_error);
            return EXIT_FAILURE;
        }

        if(i == 0)
            expected_used = decoder.pool.used;

        if(decoder.pool.used != expected_used ||
           decoder.pool.active_allocations != 31 ||
           decoder.pool.failed_allocations != 0 ||
           decoder.pool.invalid_frees != 0 ||
           vpad_pool_validate(&decoder.pool) != 0)
        {
            printf("FAIL: CREATE pool integrity at iteration %u\n", i);
            return EXIT_FAILURE;
        }

        result = vpad_libavc_destroy(&decoder);

        if(result != 0 ||
           decoder.handle != NULL ||
           decoder.pool.used != 0 ||
           decoder.pool.active_allocations != 0 ||
           decoder.pool.invalid_frees != 0 ||
           vpad_pool_available(&decoder.pool) !=
               sizeof(memory) - VPAD_POOL_ALIGNMENT ||
           vpad_pool_validate(&decoder.pool) != 0)
        {
            printf("FAIL: DELETE at iteration %u, result=%d\n",
                   i, result);
            return EXIT_FAILURE;
        }

        if((i + 1) % 100 == 0)
            printf("Completed %u lifecycle iterations\n", i + 1);
    }

    printf("\nPASS: %u complete decoder lifecycles\n", TEST_ITERATIONS);
    printf("Total allocations exercised: %u\n", TEST_ITERATIONS * 31);
    printf("Static memory per instance: %zu bytes\n", expected_used);
    printf("Final available memory: %zu bytes\n",
           vpad_pool_available(&decoder.pool));
    printf("Final active allocations: %u\n",
           decoder.pool.active_allocations);
    printf("Final pool validation: %d\n",
           vpad_pool_validate(&decoder.pool));

    return EXIT_SUCCESS;
}
