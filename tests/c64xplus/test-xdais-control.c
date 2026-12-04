#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"
#include "ih264d_structs.h"

#ifdef TEST_PADDED_STRIDE
static const IVIDDEC2_Params creation_params =
{
    sizeof(IVIDDEC2_Params),
    240,
    426,
    LIBAVCDEC_VPAD_MAX_FRAMERATE,
    LIBAVCDEC_VPAD_MAX_BITRATE,
    XDM_BYTE,
    XDM_YUV_422ILE
};
#define CREATION_PARAMS ((const IALG_Params *)&creation_params)
#define EXPECTED_STRIDE 432U
#else
#define CREATION_PARAMS NULL
#define EXPECTED_STRIDE ((LIBAVCDEC_VPAD_MAX_WIDTH + 15U) & ~15U)
#endif

static void assert_stride(const LIBAVCDEC_VPAD_Obj *obj)
{
    const dec_struct_t *dec;

    assert(obj->decoder.handle != NULL);
    assert(obj->decoder.handle->pv_codec_handle != NULL);

    dec = (const dec_struct_t *)
        obj->decoder.handle->pv_codec_handle;

    assert(dec->u4_app_disp_width == EXPECTED_STRIDE);
}

static IVIDDEC2_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2;

static void assert_params_equal(
    const IVIDDEC2_DynamicParams *a,
    const IVIDDEC2_DynamicParams *b)
{
    assert(a->size == b->size);
    assert(a->decodeHeader == b->decodeHeader);
    assert(a->displayWidth == b->displayWidth);
    assert(a->frameSkipMode == b->frameSkipMode);
    assert(a->frameOrder == b->frameOrder);
    assert(a->newFrameFlag == b->newFrameFlag);
    assert(a->mbDataFlag == b->mbDataFlag);
}

static void expect_rejected(
    LIBAVCDEC_VPAD_Obj *obj,
    IVIDDEC2_DynamicParams *params,
    const char *description)
{
    IVIDDEC2_Status status;
    IVIDDEC2_DynamicParams previous;

    previous = obj->dynamic_params;

    memset(&status, 0, sizeof(status));
    status.size = sizeof(status);

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETPARAMS, params, &status) == XDM_EFAIL);

    assert(XDM_ISUNSUPPORTEDPARAM(status.extendedError));
    assert(!XDM_ISFATALERROR(status.extendedError));

    assert_params_equal(&obj->dynamic_params, &previous);
    assert_stride(obj);

    assert(obj->initialized == XDAS_TRUE);
    assert(obj->decoder.handle != NULL);
    assert(obj->decoder.last_error == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    printf("PASS: Rejected %s\n", description);
}

int main(void)
{
    IALG_MemRec records[2];
    IALG_MemRec returned[2];
    IALG_Handle handle;
    LIBAVCDEC_VPAD_Obj *obj;
    IVIDDEC2_DynamicParams defaults;
    IVIDDEC2_DynamicParams params;
    IVIDDEC2_Status status;
    size_t initial_used;
    size_t initial_allocations;
    int i;

    memset(records, 0, sizeof(records));

    assert(fxns->ialg.algAlloc(
        CREATION_PARAMS, NULL, records) == 2);

    for(i = 0; i < 2; i++)
    {
        assert(posix_memalign(&records[i].base,
                              records[i].alignment,
                              records[i].size) == 0);
    }

    memset(records[0].base, 0, records[0].size);

    handle = (IALG_Handle)records[0].base;
    handle->fxns = &fxns->ialg;

    assert(fxns->ialg.algInit(
        handle, records, NULL, CREATION_PARAMS) == IALG_EOK);

    obj = (LIBAVCDEC_VPAD_Obj *)handle;
    assert_stride(obj);

    defaults = obj->dynamic_params;
    initial_used = obj->decoder.pool.used;
    initial_allocations = obj->decoder.pool.total_allocations;

    memset(&status, 0, sizeof(status));
    status.size = sizeof(status);

    assert(defaults.size == sizeof(defaults));
    assert(defaults.decodeHeader == XDM_DECODE_AU);
    assert(defaults.displayWidth == 0);
    assert(defaults.frameSkipMode == IVIDEO_NO_SKIP);
    assert(defaults.frameOrder == IVIDDEC2_DISPLAY_ORDER);
    assert(defaults.newFrameFlag == XDAS_TRUE);
    assert(defaults.mbDataFlag == XDAS_FALSE);

    params = defaults;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETPARAMS, &params, &status) == XDM_EOK);

    assert(status.extendedError == 0);
    assert_params_equal(&obj->dynamic_params, &params);
    assert_stride(obj);

    printf("PASS: SETPARAMS with newFrameFlag TRUE\n");

    params.newFrameFlag = XDAS_FALSE;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETPARAMS, &params, &status) == XDM_EOK);

    assert(status.extendedError == 0);
    assert_params_equal(&obj->dynamic_params, &params);
    assert_stride(obj);

    printf("PASS: SETPARAMS with newFrameFlag FALSE\n");

    expect_rejected(obj, NULL, "NULL parameters");

    params = defaults;
    params.size = 0;
    expect_rejected(obj, &params, "invalid structure size");

    params = defaults;
    params.decodeHeader = XDM_PARSE_HEADER;
    expect_rejected(obj, &params, "header-only decoding");

    params = defaults;
    params.displayWidth = 800;
    expect_rejected(obj, &params, "custom display width");

    params = defaults;
    params.frameSkipMode = -1;
    expect_rejected(obj, &params, "unsupported frame skip mode");

    params = defaults;
    params.frameOrder = IVIDDEC2_DECODE_ORDER;
    expect_rejected(obj, &params, "decode-order output");

    params = defaults;
    params.newFrameFlag = 2;
    expect_rejected(obj, &params, "invalid newFrameFlag");

    params = defaults;
    params.mbDataFlag = XDAS_TRUE;
    expect_rejected(obj, &params, "macroblock data output");

    status.extendedError = -1;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETDEFAULT, NULL, &status) == XDM_EOK);

    assert(status.extendedError == 0);
    assert_params_equal(&obj->dynamic_params, &defaults);
    assert_stride(obj);

    printf("PASS: SETDEFAULT restores defaults\n");

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        (IVIDDEC2_Cmd)0x7fff,
        &params, &status) == XDM_EUNSUPPORTED);

    assert(status.extendedError == 0);
    assert_params_equal(&obj->dynamic_params, &defaults);
    assert_stride(obj);

    printf("PASS: Unsupported control command\n");

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETDEFAULT, NULL, NULL) == XDM_EFAIL);

    status.size = 0;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETDEFAULT, NULL, &status) == XDM_EFAIL);

    status.size = sizeof(status);

    assert(fxns->control(
        NULL, XDM_SETDEFAULT,
        NULL, &status) == XDM_EFAIL);

    assert(XDM_ISFATALERROR(status.extendedError));

    printf("PASS: Invalid control arguments\n");

    for(i = 0; i < 1000; i++)
    {
        params = defaults;
        params.newFrameFlag = XDAS_FALSE;

        assert(fxns->control(
            (IVIDDEC2_Handle)obj,
            XDM_SETPARAMS,
            &params, &status) == XDM_EOK);

        assert(status.extendedError == 0);
        assert_params_equal(&obj->dynamic_params, &params);
        assert_stride(obj);

        assert(fxns->control(
            (IVIDDEC2_Handle)obj,
            XDM_SETDEFAULT,
            NULL, &status) == XDM_EOK);

        assert(status.extendedError == 0);
        assert_params_equal(&obj->dynamic_params, &defaults);
        assert_stride(obj);

        assert(obj->decoder.pool.used == initial_used);
        assert(obj->decoder.pool.total_allocations ==
               initial_allocations);
        assert(obj->decoder.pool.active_allocations == 31);
        assert(obj->decoder.pool.failed_allocations == 0);
        assert(obj->decoder.pool.invalid_frees == 0);
        assert(vpad_pool_validate(&obj->decoder.pool) == 0);
    }

    printf("PASS: 2000 repeated configuration calls\n");
    printf("PASS: No additional memory allocations\n");

    memset(returned, 0, sizeof(returned));

    assert(fxns->ialg.algFree(handle, returned) == 2);

    assert(obj->initialized == XDAS_FALSE);
    assert(obj->decoder.handle == NULL);
    assert(obj->decoder.pool.used == 0);
    assert(obj->decoder.pool.active_allocations == 0);
    assert(obj->decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    assert(vpad_pool_available(&obj->decoder.pool) ==
           records[1].size - VPAD_POOL_ALIGNMENT);

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_SETDEFAULT, NULL, &status) == XDM_EFAIL);

    assert(XDM_ISFATALERROR(status.extendedError));

    printf("PASS: Control rejected after destruction\n");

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

    printf("PASS: Complete memory recovery\n");
    printf("PASS: All XDAIS control tests\n");

    printf("PASS: Native display stride preserved (%u pixels)\n",
           (unsigned)EXPECTED_STRIDE);

    return 0;
}
