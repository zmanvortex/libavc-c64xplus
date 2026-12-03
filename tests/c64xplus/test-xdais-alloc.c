#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "libavcdec_vpad.h"

static IALG_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2.ialg;

static IVIDDEC2_Params make_params(int width, int height)
{
    IVIDDEC2_Params params;

    memset(&params, 0, sizeof(params));

    params.size = sizeof(params);
    params.maxWidth = width;
    params.maxHeight = height;
    params.maxFrameRate = 30000;
    params.maxBitRate = 6000000;
    params.dataEndianness = XDM_BYTE;
    params.forceChromaFormat = XDM_YUV_422ILE;

    return params;
}

static void check_alloc(const IVIDDEC2_Params *params,
                        size_t expected_size)
{
    IALG_MemRec records[2];
    IALG_Fxns *parent = fxns;
    unsigned char sentinel[2];
    int i;

    memset(records, 0, sizeof(records));

    records[0].base = &sentinel[0];
    records[1].base = &sentinel[1];

    for(i = 0; i < 10; i++)
    {
        assert(fxns->algAlloc(
            (const IALG_Params *)params,
            &parent, records) == 2);

        assert(parent == NULL);

        assert(records[0].size == sizeof(LIBAVCDEC_VPAD_Obj));
        assert(records[1].size == expected_size);

        assert(records[0].alignment == 128);
        assert(records[1].alignment == 128);

        assert(records[0].space == IALG_EXTERNAL);
        assert(records[1].space == IALG_EXTERNAL);

        assert(records[0].attrs == IALG_PERSIST);
        assert(records[1].attrs == IALG_PERSIST);

        assert(records[0].base == &sentinel[0]);
        assert(records[1].base == &sentinel[1]);
    }

    printf("PASS: %ldx%ld, pool=%u MiB\n",
           params ? params->maxWidth : 720,
           params ? params->maxHeight : 480,
           (unsigned)(expected_size / (1024U * 1024U)));
}

static void check_rejected(const IVIDDEC2_Params *params)
{
    IALG_MemRec records[2];

    memset(records, 0, sizeof(records));

    assert(fxns->algAlloc(
        (const IALG_Params *)params,
        NULL, records) == IALG_EFAIL);
}

int main(void)
{
    IVIDDEC2_Params params;

    assert(fxns->algNumAlloc() == 2);
    assert(fxns->algActivate == NULL);
    assert(fxns->algDeactivate == NULL);
    assert(fxns->algMoved == NULL);

    check_alloc(NULL, LIBAVCDEC_VPAD_POOL_LARGE);

    params = make_params(320, 240);
    check_alloc(&params, LIBAVCDEC_VPAD_POOL_SMALL);

    params = make_params(352, 288);
    check_alloc(&params, LIBAVCDEC_VPAD_POOL_MEDIUM);

    params = make_params(640, 360);
    check_alloc(&params, LIBAVCDEC_VPAD_POOL_MEDIUM);

    params = make_params(640, 480);
    check_alloc(&params, LIBAVCDEC_VPAD_POOL_LARGE);

    params = make_params(720, 480);
    check_alloc(&params, LIBAVCDEC_VPAD_POOL_LARGE);

    params = make_params(1280, 720);
    check_rejected(&params);

    params = make_params(720, 576);
    check_rejected(&params);

    params = make_params(0, 240);
    check_rejected(&params);

    params = make_params(-320, 240);
    check_rejected(&params);

    params = make_params(319, 240);
    check_rejected(&params);

    params = make_params(320, 239);
    check_rejected(&params);

    params = make_params(320, 240);
    params.forceChromaFormat = XDM_YUV_420P;
    check_rejected(&params);

    params = make_params(320, 240);
    params.dataEndianness = XDM_LE_32;
    check_rejected(&params);

    params = make_params(320, 240);
    params.maxFrameRate = 60000;
    check_rejected(&params);

    params = make_params(320, 240);
    params.maxBitRate = 10000000;
    check_rejected(&params);

    params = make_params(320, 240);
    params.size = 0;
    check_rejected(&params);

    printf("PASS: All 11 invalid parameter cases rejected\n");
    printf("PASS: All XDAIS allocation tests\n");

    return 0;
}
