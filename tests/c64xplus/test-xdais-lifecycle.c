#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"

static IALG_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2.ialg;

static void test_lifecycle(int width, int height,
                           int iterations)
{
    IVIDDEC2_Params params;
    IALG_MemRec records[2];
    IALG_MemRec returned[2];
    LIBAVCDEC_VPAD_Obj *obj;
    IALG_Handle handle;
    size_t static_used = 0;
    int i, j;

    memset(&params, 0, sizeof(params));
    memset(records, 0, sizeof(records));

    params.size = sizeof(params);
    params.maxWidth = width;
    params.maxHeight = height;
    params.maxFrameRate = 30000;
    params.maxBitRate = 6000000;
    params.dataEndianness = XDM_BYTE;
    params.forceChromaFormat = XDM_YUV_422ILE;

    assert(fxns->algAlloc(
        (const IALG_Params *)&params,
        NULL, records) == 2);

    for(j = 0; j < 2; j++)
    {
        assert(posix_memalign(&records[j].base,
                              records[j].alignment,
                              records[j].size) == 0);
    }

    for(i = 0; i < iterations; i++)
    {
        memset(records[0].base, 0, records[0].size);

        handle = (IALG_Handle)records[0].base;
        handle->fxns = fxns;

        assert(fxns->algInit(
            handle, records, NULL,
            (const IALG_Params *)&params) == IALG_EOK);

        obj = (LIBAVCDEC_VPAD_Obj *)handle;

        assert(handle->fxns == fxns);
        assert(obj->initialized == XDAS_TRUE);
        assert(obj->flushing == XDAS_FALSE);

        assert(obj->decoder.handle != NULL);
        assert(obj->decoder.last_error == 0);

        assert(obj->pool_base == records[1].base);
        assert(obj->pool_size == records[1].size);

        assert(obj->params.maxWidth == width);
        assert(obj->params.maxHeight == height);

        assert(obj->dynamic_params.decodeHeader ==
               XDM_DECODE_AU);
        assert(obj->dynamic_params.frameOrder ==
               IVIDDEC2_DISPLAY_ORDER);

        assert(obj->decoder.pool.active_allocations == 31);
        assert(obj->decoder.pool.failed_allocations == 0);
        assert(obj->decoder.pool.invalid_frees == 0);
        assert(vpad_pool_validate(&obj->decoder.pool) == 0);

        if(i == 0)
            static_used = obj->decoder.pool.used;

        assert(obj->decoder.pool.used == static_used);

        memset(returned, 0, sizeof(returned));

        assert(fxns->algFree(handle, returned) == 2);

        assert(obj->initialized == XDAS_FALSE);
        assert(obj->decoder.handle == NULL);
        assert(obj->decoder.last_error == 0);
        assert(obj->decoder.pool.active_allocations == 0);
        assert(obj->decoder.pool.used == 0);
        assert(obj->decoder.pool.invalid_frees == 0);
        assert(vpad_pool_validate(&obj->decoder.pool) == 0);

        assert(vpad_pool_available(&obj->decoder.pool) ==
               records[1].size - VPAD_POOL_ALIGNMENT);

        for(j = 0; j < 2; j++)
        {
            assert(returned[j].base == records[j].base);
            assert(returned[j].size == records[j].size);
            assert(returned[j].alignment == records[j].alignment);
            assert(returned[j].space == records[j].space);
            assert(returned[j].attrs == records[j].attrs);
        }

        assert(handle->fxns == fxns);
    }

    printf("PASS: %dx%d, pool=%u MiB, iterations=%d, static=%u bytes\n",
           width, height,
           (unsigned)(records[1].size / (1024U * 1024U)),
           iterations, (unsigned)static_used);

    free(records[1].base);
    free(records[0].base);
}

int main(void)
{
    test_lifecycle(320, 240, 1000);
    test_lifecycle(640, 360, 1000);
    test_lifecycle(720, 480, 1000);

    printf("PASS: 3000 XDAIS lifecycle iterations\n");
    printf("PASS: All XDAIS lifecycle tests\n");

    return 0;
}
