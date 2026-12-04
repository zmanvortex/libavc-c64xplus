#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libavcdec_vpad.h"

static void test_resolution(int width, int height)
{
    IVIDDEC2_Params params;
    IVIDDEC2_Status status;
    IALG_MemRec records[LIBAVCDEC_VPAD_MEMRECS];
    IALG_MemRec released[LIBAVCDEC_VPAD_MEMRECS];
    LIBAVCDEC_VPAD_Obj *obj;
    IVIDDEC2_Handle handle;
    size_t allocations;
    size_t used;
    int input_size;
    int output_size;
    unsigned char data[32];
    int i;
    int j;

    memset(&params, 0, sizeof(params));
    memset(records, 0, sizeof(records));
    memset(released, 0, sizeof(released));

    params.size = sizeof(params);
    params.maxWidth = width;
    params.maxHeight = height;
    params.maxFrameRate = 30000;
    params.maxBitRate = 6000000;
    params.dataEndianness = XDM_BYTE;
    params.forceChromaFormat = XDM_YUV_422ILE;

    input_size = width * height * 3 / 2;
    if(input_size < 256000)
        input_size = 256000;

    output_size = ((width + 15) & ~15) * height * 2;

    assert(LIBAVCDEC_VPAD_IALG.algAlloc(
        (const IALG_Params *)&params, NULL, records)
        == LIBAVCDEC_VPAD_MEMRECS);

    for(i = 0; i < LIBAVCDEC_VPAD_MEMRECS; i++)
    {
        assert(posix_memalign(&records[i].base,
                             records[i].alignment,
                             records[i].size) == 0);

        memset(records[i].base, 0, records[i].size);
    }

    obj = (LIBAVCDEC_VPAD_Obj *)records[0].base;
    obj->alg.fxns = &LIBAVCDEC_VPAD_IALG;
    handle = (IVIDDEC2_Handle)obj;

    assert(LIBAVCDEC_VPAD_IALG.algInit(
        (IALG_Handle)obj, records, NULL,
        (const IALG_Params *)&params) == IALG_EOK);

    allocations = obj->decoder.pool.total_allocations;
    used = obj->decoder.pool.used;

    memset(data, 0x5a, sizeof(data));

    for(i = 0; i < 1000; i++)
    {
        memset(&status, 0, sizeof(status));
        status.size = sizeof(status);
        status.data.buf = (XDAS_Int8 *)data;
        status.data.bufSize = sizeof(data);

        assert(LIBAVCDEC_VPAD_IVIDDEC2.control(
            handle, XDM_GETBUFINFO, NULL, &status)
            == XDM_EOK);

        assert(status.extendedError == 0);
        assert(status.maxNumDisplayBufs == 1);
        assert(status.bufInfo.minNumInBufs == 1);
        assert(status.bufInfo.minNumOutBufs == 1);
        assert(status.bufInfo.minInBufSize[0] == input_size);
        assert(status.bufInfo.minOutBufSize[0] == output_size);

        for(j = 1; j < XDM_MAX_IO_BUFFERS; j++)
        {
            assert(status.bufInfo.minInBufSize[j] == 0);
            assert(status.bufInfo.minOutBufSize[j] == 0);
        }

        assert(status.data.buf == (XDAS_Int8 *)data);
        assert(status.data.bufSize == sizeof(data));

        assert(LIBAVCDEC_VPAD_IVIDDEC2.control(
            handle, XDM_GETSTATUS, NULL, &status)
            == XDM_EOK);

        assert(status.extendedError == 0);
        assert(status.maxNumDisplayBufs == 1);
        assert(status.outputWidth == 0);
        assert(status.outputHeight == 0);
        assert(status.frameRate == 0);
        assert(status.bitRate == 0);
        assert(status.outputChromaFormat == XDM_YUV_422ILE);
        assert(status.bufInfo.minNumInBufs == 1);
        assert(status.bufInfo.minNumOutBufs == 1);
        assert(status.bufInfo.minInBufSize[0] == input_size);
        assert(status.bufInfo.minOutBufSize[0] == output_size);

        assert(status.data.buf == (XDAS_Int8 *)data);
        assert(status.data.bufSize == sizeof(data));

        for(j = 0; j < (int)sizeof(data); j++)
            assert(data[j] == 0x5a);

        assert(obj->decoder.pool.total_allocations == allocations);
        assert(obj->decoder.pool.used == used);
        assert(vpad_pool_validate(&obj->decoder.pool) == 0);
    }

    assert(LIBAVCDEC_VPAD_IALG.algFree(
        (IALG_Handle)obj, released)
        == LIBAVCDEC_VPAD_MEMRECS);

    assert(obj->decoder.handle == NULL);
    assert(obj->decoder.pool.used == 0);
    assert(obj->decoder.pool.active_allocations == 0);
    assert(obj->decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    for(i = 0; i < LIBAVCDEC_VPAD_MEMRECS; i++)
    {
        assert(released[i].base == records[i].base);
        assert(released[i].size == records[i].size);
        assert(released[i].alignment == records[i].alignment);
    }

    for(i = LIBAVCDEC_VPAD_MEMRECS - 1; i >= 0; i--)
        free(records[i].base);

    printf("PASS: %dx%d input=%d output=%d (2000 queries)\n",
           width, height, input_size, output_size);
}

int main(void)
{
    test_resolution(320, 240);
    test_resolution(352, 288);
    test_resolution(426, 240);
    test_resolution(640, 360);
    test_resolution(640, 480);
    test_resolution(720, 480);

    printf("PASS: 12000 total query calls\n");
    printf("PASS: Caller-owned status data preserved\n");
    printf("PASS: No additional memory allocations\n");
    printf("PASS: Complete memory recovery\n");
    printf("PASS: All XDAIS query tests\n");

    return 0;
}
