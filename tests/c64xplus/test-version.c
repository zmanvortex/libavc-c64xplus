#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "vpad_libavc.h"

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;

int main(void)
{
    char reference[1024];
    char buffer[1024];
    size_t required;
    size_t initial_used;
    size_t initial_allocations;
    size_t i;
    int iteration;

    assert(vpad_libavc_create(
        &decoder, memory, sizeof(memory)) == 0);

    initial_used = decoder.pool.used;
    initial_allocations = decoder.pool.total_allocations;

    memset(reference, 0xa5, sizeof(reference));

    assert(vpad_libavc_get_version(
        &decoder, reference, sizeof(reference)) == 0);

    assert(decoder.last_error == 0);
    assert(memchr(reference, 0, sizeof(reference)) != NULL);

    required = strlen(reference) + 1;

    assert(required > 1);
    assert(required < sizeof(reference));

    printf("Version: %s\n", reference);
    printf("Required buffer size: %zu bytes\n", required);

    puts("PASS: Version string and NULL termination");

    memset(buffer, 0xa5, sizeof(buffer));

    assert(vpad_libavc_get_version(
        &decoder, buffer, required) == 0);

    assert(memcmp(buffer, reference, required) == 0);

    for(i = required; i < sizeof(buffer); i++)
        assert((unsigned char)buffer[i] == 0xa5);

    puts("PASS: Exact-size buffer and boundary protection");

    for(i = 1; i < required; i++)
    {
        size_t j;

        memset(buffer, 0xa5, sizeof(buffer));

        assert(vpad_libavc_get_version(
            &decoder, buffer, i) == -1);

        assert(decoder.last_error != 0);

        for(j = 0; j < sizeof(buffer); j++)
            assert((unsigned char)buffer[j] == 0xa5);
    }

    puts("PASS: All insufficient buffer sizes rejected");
    puts("PASS: Destination unchanged on failure");

    assert(vpad_libavc_get_version(
        NULL, buffer, sizeof(buffer)) == -1);

    assert(vpad_libavc_get_version(
        &decoder, NULL, sizeof(buffer)) == -1);

    assert(vpad_libavc_get_version(
        &decoder, buffer, 0) == -1);

    assert(vpad_libavc_get_version(
        &decoder, buffer, (size_t)0x80000000U) == -1);

    puts("PASS: Invalid arguments rejected");

    for(iteration = 0; iteration < 1000; iteration++)
    {
        memset(buffer, 0xa5, sizeof(buffer));

        assert(vpad_libavc_get_version(
            &decoder, buffer, sizeof(buffer)) == 0);

        assert(decoder.last_error == 0);
        assert(memcmp(buffer, reference, required) == 0);

        assert(decoder.pool.used == initial_used);
        assert(decoder.pool.total_allocations ==
               initial_allocations);
        assert(decoder.pool.active_allocations == 31);
        assert(decoder.pool.failed_allocations == 0);
        assert(decoder.pool.invalid_frees == 0);
        assert(vpad_pool_validate(&decoder.pool) == 0);
    }

    puts("PASS: 1000 repeated version queries");
    puts("PASS: Native error cleared after successful query");
    puts("PASS: No additional memory allocations");

    assert(vpad_libavc_destroy(&decoder) == 0);

    assert(decoder.handle == NULL);
    assert(decoder.pool.used == 0);
    assert(decoder.pool.active_allocations == 0);
    assert(decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&decoder.pool) == 0);

    assert(vpad_pool_available(&decoder.pool) ==
           sizeof(memory) - VPAD_POOL_ALIGNMENT);

    assert(vpad_libavc_get_version(
        &decoder, buffer, sizeof(buffer)) == -1);

    puts("PASS: Version query rejected after destruction");
    puts("PASS: Complete memory recovery");
    puts("PASS: All native GETVERSION tests");

    return 0;
}
