#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"
#include "ih264d_structs.h"

static IALG_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2.ialg;

static IALG_Handle create_instance(IALG_MemRec *records, int width, int height)
{
    IALG_Handle handle;
    IVIDDEC2_Params params = {
        sizeof(IVIDDEC2_Params),
        height,
        width,
        30000,
        6000000,
        XDM_BYTE,
        XDM_YUV_422ILE
    };
    int i;

    memset(records, 0, 2 * sizeof(*records));

    assert(fxns->algAlloc((IALG_Params *)&params, NULL, records) == 2);
    assert(records[1].size ==
           (width == 320 ? LIBAVCDEC_VPAD_POOL_SMALL :
                           LIBAVCDEC_VPAD_POOL_LARGE));

    for(i = 0; i < 2; i++)
    {
        assert(posix_memalign(&records[i].base,
                              records[i].alignment,
                              records[i].size) == 0);
    }

    memset(records[0].base, 0, records[0].size);

    handle = (IALG_Handle)records[0].base;
    handle->fxns = fxns;

    assert(fxns->algInit(handle, records, NULL, (IALG_Params *)&params) ==
           IALG_EOK);

    return handle;
}

static void check_instance(IALG_Handle handle, int width, int height)
{
    LIBAVCDEC_VPAD_Obj *obj;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    assert(handle->fxns == fxns);
    assert(obj->initialized == XDAS_TRUE);
    assert(obj->decoder.handle != NULL);
    assert(obj->params.maxWidth == width);
    assert(obj->params.maxHeight == height);

    {
        dec_struct_t *native =
            (dec_struct_t *)obj->decoder.handle->pv_codec_handle;

        assert(native != NULL);
        assert(native->u2_vpad_max_width == width);
        assert(native->u2_vpad_max_height == height);
    }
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
    IVIDDEC2_Status status;
    int i;

    for(i = 0; i < 100; i++)
    {
        a = create_instance(records_a, 320, 240);
        b = create_instance(records_b, 720, 480);

        obj_a = (LIBAVCDEC_VPAD_Obj *)a;
        obj_b = (LIBAVCDEC_VPAD_Obj *)b;

        assert(a != b);
        assert(obj_a->pool_base != obj_b->pool_base);
        assert(obj_a->decoder.handle != obj_b->decoder.handle);

        check_instance(a, 320, 240);
        check_instance(b, 720, 480);

        /* Reject invalid native limit configurations. */
        assert(vpad_libavc_set_limits(NULL, 320, 240) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 0, 240) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 320, 0) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 321, 240) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 320, 241) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 722, 480) == -1);
        assert(vpad_libavc_set_limits(&obj_a->decoder, 720, 482) == -1);

        check_instance(a, 320, 240);
        check_instance(b, 720, 480);

        /* Verify that changing one native instance is isolated. */
        assert(vpad_libavc_set_limits(&obj_a->decoder, 160, 120) == 0);

        {
            dec_struct_t *native =
                (dec_struct_t *)obj_a->decoder.handle->pv_codec_handle;

            assert(native->u2_vpad_max_width == 160);
            assert(native->u2_vpad_max_height == 120);
        }

        check_instance(b, 720, 480);

        /* Restore consistency with the XDAIS creation parameters. */
        assert(vpad_libavc_set_limits(&obj_a->decoder, 320, 240) == 0);

        memset(&status, 0, sizeof(status));
        status.size = sizeof(status);

        assert(LIBAVCDEC_VPAD_IVIDDEC2.control(
            (IVIDDEC2_Handle)a, XDM_RESET, NULL, &status) ==
            IVIDDEC2_EOK);

        assert(status.extendedError == 0);

        check_instance(a, 320, 240);
        check_instance(b, 720, 480);

        memset(&status, 0, sizeof(status));
        status.size = sizeof(status);

        assert(LIBAVCDEC_VPAD_IVIDDEC2.control(
            (IVIDDEC2_Handle)b, XDM_RESET, NULL, &status) ==
            IVIDDEC2_EOK);

        assert(status.extendedError == 0);

        check_instance(a, 320, 240);
        check_instance(b, 720, 480);

        if(i & 1)
        {
            destroy_instance(a, records_a);
            check_instance(b, 720, 480);
            destroy_instance(b, records_b);
        }
        else
        {
            destroy_instance(b, records_b);
            check_instance(a, 320, 240);
            destroy_instance(a, records_a);
        }
    }

    puts("PASS: XDAIS creation parameter propagation");
    puts("PASS: Resolution-specific memory pool sizing");
    puts("PASS: Independent native resolution limits");
    puts("PASS: Invalid resolution limit rejection");
    puts("PASS: XDM_RESET preserves resolution limits");
    puts("PASS: Complete memory recovery");
    puts("PASS: 100 dual-instance resolution limit iterations");
    puts("PASS: All XDAIS resolution limit tests");

    return 0;
}
