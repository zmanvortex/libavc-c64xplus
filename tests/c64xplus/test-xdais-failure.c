#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"

static IALG_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2.ialg;

static void test_failure(int scenario, const char *description)
{
    IVIDDEC2_Params params;
    IALG_MemRec records[2];
    IALG_MemRec returned[2];
    IALG_Handle handle;
    LIBAVCDEC_VPAD_Obj *obj;
    void *original_pool;
    int i;

    memset(&params, 0, sizeof(params));
    memset(records, 0, sizeof(records));

    params.size = sizeof(params);
    params.maxWidth = 320;
    params.maxHeight = 240;
    params.maxFrameRate = 30000;
    params.maxBitRate = 6000000;
    params.dataEndianness = XDM_BYTE;
    params.forceChromaFormat = XDM_YUV_422ILE;

    assert(fxns->algAlloc(
        (const IALG_Params *)&params,
        NULL, records) == 2);

    assert(posix_memalign(&records[0].base,
                          records[0].alignment,
                          records[0].size) == 0);

    assert(posix_memalign(&original_pool,
                          records[1].alignment,
                          records[1].size + VPAD_POOL_ALIGNMENT) == 0);

    records[1].base = original_pool;

    memset(records[0].base, 0, records[0].size);

    handle = (IALG_Handle)records[0].base;
    handle->fxns = fxns;

    switch(scenario)
    {
        case 0:
            params.maxWidth = 1280;
            break;

        case 1:
            params.size = 0;
            break;

        case 2:
            records[1].size = 4096;
            break;

        case 3:
            records[1].base = NULL;
            break;

        case 4:
            records[1].base =
                (unsigned char *)original_pool + 1;
            break;

        default:
            assert(0);
    }

    assert(fxns->algInit(
        handle, records, NULL,
        (const IALG_Params *)&params) == IALG_EFAIL);

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    assert(handle->fxns == fxns);
    assert(obj->initialized == XDAS_FALSE);
    assert(obj->flushing == XDAS_FALSE);
    assert(obj->decoder.handle == NULL);

    assert(obj->pool_base == records[1].base);
    assert(obj->pool_size == records[1].size);

    memset(returned, 0, sizeof(returned));

    assert(fxns->algFree(handle, returned) == 2);

    for(i = 0; i < 2; i++)
    {
        assert(returned[i].base == records[i].base);
        assert(returned[i].size == records[i].size);
        assert(returned[i].alignment == records[i].alignment);
        assert(returned[i].space == records[i].space);
        assert(returned[i].attrs == records[i].attrs);
    }

    assert(handle->fxns == fxns);
    assert(obj->initialized == XDAS_FALSE);
    assert(obj->decoder.handle == NULL);

    free(original_pool);
    free(records[0].base);

    printf("PASS: %s\n", description);
}

int main(void)
{
    test_failure(0, "Unsupported maximum resolution");
    test_failure(1, "Invalid parameter structure size");
    test_failure(2, "Insufficient pool capacity");
    test_failure(3, "NULL pool address");
    test_failure(4, "Misaligned pool address");

    printf("PASS: All XDAIS initialization failure tests\n");

    return 0;
}
