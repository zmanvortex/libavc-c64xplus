#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"

static IALG_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2.ialg;

static IALG_Handle create_instance(IALG_MemRec *records)
{
    IALG_Handle handle;
    int i;

    memset(records, 0, 2 * sizeof(*records));

    assert(fxns->algAlloc(NULL, NULL, records) == 2);
    assert(records[1].size == LIBAVCDEC_VPAD_POOL_LARGE);

    for(i = 0; i < 2; i++)
    {
        assert(posix_memalign(&records[i].base,
                              records[i].alignment,
                              records[i].size) == 0);
    }

    memset(records[0].base, 0, records[0].size);

    handle = (IALG_Handle)records[0].base;
    handle->fxns = fxns;

    assert(fxns->algInit(handle, records, NULL, NULL) ==
           IALG_EOK);

    return handle;
}

static void check_instance(IALG_Handle handle)
{
    LIBAVCDEC_VPAD_Obj *obj;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    assert(handle->fxns == fxns);
    assert(obj->initialized == XDAS_TRUE);
    assert(obj->decoder.handle != NULL);
    assert(obj->params.maxWidth == 720);
    assert(obj->params.maxHeight == 480);
    assert(obj->decoder.pool.active_allocations == 31);
    assert(obj->decoder.pool.used == 678784);
    assert(obj->decoder.pool.invalid_frees == 0);
    assert(obj->decoder.pool.failed_allocations == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);
}

static void destroy_instance(IALG_Handle handle,
                             IALG_MemRec *records)
{
    LIBAVCDEC_VPAD_Obj *obj;
    IALG_MemRec returned[2];
    int i;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    memset(returned, 0, sizeof(returned));

    assert(fxns->algFree(handle, returned) == 2);
    assert(obj->initialized == XDAS_FALSE);
    assert(obj->decoder.handle == NULL);
    assert(obj->decoder.pool.active_allocations == 0);
    assert(obj->decoder.pool.used == 0);
    assert(obj->decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    for(i = 0; i < 2; i++)
    {
        assert(returned[i].base == records[i].base);
        assert(returned[i].size == records[i].size);
        assert(returned[i].alignment == records[i].alignment);
        assert(returned[i].space == records[i].space);
        assert(returned[i].attrs == records[i].attrs);
    }

    free(records[1].base);
    free(records[0].base);
}

int main(void)
{
    IALG_MemRec records_a[2];
    IALG_MemRec records_b[2];
    IALG_Handle a, b;
    LIBAVCDEC_VPAD_Obj *obj_a, *obj_b;
    int i;

    for(i = 0; i < 100; i++)
    {
        a = create_instance(records_a);
        b = create_instance(records_b);

        obj_a = (LIBAVCDEC_VPAD_Obj *)a;
        obj_b = (LIBAVCDEC_VPAD_Obj *)b;

        assert(a != b);
        assert(obj_a->pool_base != obj_b->pool_base);
        assert(obj_a->decoder.handle != obj_b->decoder.handle);

        check_instance(a);
        check_instance(b);

        if(i & 1)
        {
            destroy_instance(a, records_a);
            check_instance(b);
            destroy_instance(b, records_b);
        }
        else
        {
            destroy_instance(b, records_b);
            check_instance(a);
            destroy_instance(a, records_a);
        }
    }

    printf("PASS: Default XDAIS initialization parameters\n");
    printf("PASS: Independent decoder handles and memory pools\n");
    printf("PASS: Alternating instance destruction order\n");
    printf("PASS: 100 dual-instance lifecycle iterations\n");
    printf("PASS: All XDAIS multiple-instance tests\n");

    return 0;
}
