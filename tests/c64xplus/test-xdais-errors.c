#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "libavcdec_vpad.h"

#define WIDTH 320
#define HEIGHT 240
#define FRAME_SIZE (WIDTH * HEIGHT * 2)
#define EXPECTED_FRAMES 150

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static unsigned char output[FRAME_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static LIBAVCDEC_VPAD_Obj obj
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));
static IALG_MemRec memTab[LIBAVCDEC_VPAD_MEMRECS];


#define decoder (obj.decoder)
#define HANDLE ((IVIDDEC2_Handle)&obj)
#define FXNS LIBAVCDEC_VPAD_IVIDDEC2


static size_t find_aud(const unsigned char *data,
                       size_t size, size_t start)
{
    size_t i;
    size_t prefix;

    for(i = start; i + 3 < size; i++)
    {
        prefix = 0;

        if(data[i] == 0 && data[i + 1] == 0)
        {
            if(data[i + 2] == 1)
                prefix = 3;
            else if(i + 4 < size &&
                    data[i + 2] == 0 && data[i + 3] == 1)
                prefix = 4;
        }

        if(prefix && (data[i + prefix] & 0x1f) == 9)
            return i;
    }

    return size;
}


static unsigned int next_id;

#ifdef LIBAVC_TEST_CACHE
static unsigned int cache_calls;
static unsigned int cache_error_calls;
static unsigned int cache_no_output_calls;
static unsigned int cache_display_calls;

void vpad_test_cache_wb_inv(void *addr, XDAS_Int32 size)
{
    assert(addr == output);
    assert(size == (XDAS_Int32)sizeof(output));
    cache_calls++;
}
#endif

static XDAS_Int32 decode(unsigned char *data,
                         size_t size,
                         IVIDDEC2_OutArgs *args)
{
    XDM1_BufDesc inBufs;
    XDM_BufDesc outBufs;
    IVIDDEC2_InArgs inArgs;
    XDAS_Int8 *outPtr = (XDAS_Int8 *)output;
    XDAS_Int32 outSize = sizeof(output);

    memset(&inBufs, 0, sizeof(inBufs));
    memset(&outBufs, 0, sizeof(outBufs));
    memset(&inArgs, 0, sizeof(inArgs));
    memset(args, 0, sizeof(*args));

    inBufs.numBufs = 1;
    inBufs.descs[0].buf = (XDAS_Int8 *)data;
    inBufs.descs[0].bufSize = (XDAS_Int32)size;

    outBufs.numBufs = 1;
    outBufs.bufs = &outPtr;
    outBufs.bufSizes = &outSize;

    inArgs.size = sizeof(inArgs);
    inArgs.numBytes = (XDAS_Int32)size;
    inArgs.inputID = (XDAS_Int32)++next_id;
    args->size = sizeof(*args);

#ifdef LIBAVC_TEST_CACHE
    {
        XDAS_Int32 result;
        unsigned int before = cache_calls;

        result = FXNS.process(HANDLE,
                             size ? &inBufs : NULL,
                             &outBufs, &inArgs, args);

        if(result != IVIDDEC2_EOK)
        {
            assert(cache_calls == before + 1);
            assert(args->outputID[0] == 0);
            cache_error_calls++;
        }
        else if(args->outputID[0] == 0)
        {
            assert(cache_calls == before + 1);
            cache_no_output_calls++;
        }
        else
        {
            assert(cache_calls == before);
            cache_display_calls++;
        }

        return result;
    }
#else
    return FXNS.process(HANDLE,
                        size ? &inBufs : NULL,
                        &outBufs, &inArgs, args);
#endif
}

static void control(XDM_CmdId cmd)
{
    IVIDDEC2_Status status;

    memset(&status, 0, sizeof(status));
    status.size = sizeof(status);

    assert(FXNS.control(HANDLE, cmd, NULL,
                        &status) == IVIDDEC2_EOK);

    assert(vpad_pool_validate(&decoder.pool) == 0);
}

static unsigned char *load_stream(const char *path,
                                  size_t *size)
{
    FILE *fp;
    unsigned char *data;
    long length;

    fp = fopen(path, "rb");
    assert(fp != NULL);
    assert(fseek(fp, 0, SEEK_END) == 0);

    length = ftell(fp);
    assert(length > 0 && length < 16 * 1024 * 1024);

    rewind(fp);

    *size = (size_t)length;
    data = calloc(1, *size + 128);

    assert(data != NULL);
    assert(fread(data, 1, *size, fp) == *size);

    fclose(fp);

    return data;
}

static void check_failure(const char *name,
                          unsigned char *data,
                          size_t size,
                          XDAS_Int32 expected_flags,
                          UWORD32 expected_native)
{
    IVIDDEC2_OutArgs args;
    XDAS_Int32 result;
    unsigned int i;

    result = decode(data, size, &args);

    printf("%s: status=%ld native=0x%08x XDM=0x%08lx consumed=%ld\n",
           name, (long)result,
           decoder.last_error,
           (unsigned long)args.decodedBufs.extendedError,
           (long)args.bytesConsumed);

    assert(result == IVIDDEC2_EFAIL);
    assert(args.decodedBufs.extendedError != 0);

    if(expected_flags != 0)
        assert(args.decodedBufs.extendedError == expected_flags);

    if(expected_native != 0)
        assert(decoder.last_error == expected_native);

    for(i = 0; i < IVIDDEC2_MAX_IO_BUFFERS; i++)
    {
        assert(args.outputID[i] == 0);
        assert(args.displayBufs[i].numBufs == 0);
        assert(args.freeBufID[i] ==
               (i == 0 ? (XDAS_Int32)next_id : 0));
    }

    assert(args.bytesConsumed >= 0);
    assert((size_t)args.bytesConsumed <= size);
    assert(args.outBufsInUseFlag == XDAS_FALSE);
    assert(vpad_pool_validate(&decoder.pool) == 0);
    assert(decoder.pool.failed_allocations == 0);
    assert(decoder.pool.invalid_frees == 0);

    printf("PASS: %s\n", name);
}

static void check_rejected_stream(const char *path,
                                  XDAS_Int32 flags,
                                  UWORD32 native_error)
{
    unsigned char *data;
    size_t size;
    size_t end;
    size_t static_usage = decoder.pool.used;

    data = load_stream(path, &size);

    assert(find_aud(data, size, 0) == 0);

    end = find_aud(data, size, 4);

    check_failure(path, data, end, flags, native_error);

    assert(decoder.pool.used == static_usage);

    free(data);

    control(XDM_RESET);

    assert(decoder.pool.used == static_usage);
}

static void check_recovery(void)
{
    unsigned char *data;
    size_t size;
    size_t pos = 0;
    size_t end;
    size_t static_usage = decoder.pool.used;
    unsigned int frames = 0;
    unsigned int calls;
    IVIDDEC2_OutArgs args;

    data = load_stream(
        "test-streams/limits-320x240.h264", &size);

    while(pos < size)
    {
        end = find_aud(data, size, pos + 4);

        while(pos < end)
        {
            assert(decode(data + pos, end - pos,
                          &args) == IVIDDEC2_EOK);

            assert(args.decodedBufs.extendedError == 0);
            assert(args.bytesConsumed > 0);
            assert((size_t)args.bytesConsumed <= end - pos);

            pos += (size_t)args.bytesConsumed;

            if(args.outputID[0] != 0)
                frames++;

            assert(vpad_pool_validate(&decoder.pool) == 0);
        }
    }

    control(XDM_FLUSH);

    for(calls = 0; calls < 64; calls++)
    {
        assert(decode(NULL, 0, &args) == IVIDDEC2_EOK);
        assert(args.decodedBufs.extendedError == 0);

        if(args.outputID[0] == 0)
            break;

        frames++;
    }

    assert(calls < 64);
    assert(frames == 15);

    free(data);

    control(XDM_RESET);

    assert(decoder.pool.used == static_usage);
    assert(decoder.pool.failed_allocations == 0);
    assert(decoder.pool.invalid_frees == 0);

    printf("PASS: RESET recovery, %u output frames\n", frames);
}

int main(void)
{
    IVIDDEC2_Params params;
    unsigned char malformed[384];
    size_t static_usage;

    memset(&params, 0, sizeof(params));
    memset(memTab, 0, sizeof(memTab));
    memset(&obj, 0, sizeof(obj));

    params.size = sizeof(params);
    params.maxWidth = WIDTH;
    params.maxHeight = HEIGHT;
    params.maxFrameRate = 30000;
    params.maxBitRate = 6000000;
    params.dataEndianness = XDM_BYTE;
    params.forceChromaFormat = XDM_YUV_422ILE;

    assert(FXNS.ialg.algAlloc(
        (const IALG_Params *)&params, NULL,
        memTab) == LIBAVCDEC_VPAD_MEMRECS);

    assert(memTab[0].size <= sizeof(obj));
    assert(memTab[1].size <= sizeof(memory));

    memTab[0].base = &obj;
    memTab[1].base = memory;
    obj.alg.fxns = &FXNS.ialg;

    assert(FXNS.ialg.algInit(
        (IALG_Handle)&obj, memTab, NULL,
        (const IALG_Params *)&params) == IALG_EOK);

    static_usage = decoder.pool.used;

    check_rejected_stream(
        "test-streams/limits-336x240.h264",
        (1U << XDM_FATALERROR) |
        (1U << XDM_UNSUPPORTEDINPUT),
        0x4011U);

    check_recovery();

    check_rejected_stream(
        "test-streams/limits-interlaced.h264",
        1U << XDM_FATALERROR,
        0x4059U);

    check_recovery();

    memset(malformed, 0, sizeof(malformed));
    memset(malformed, 0x5a, 256);

    check_failure("Malformed compressed input",
                  malformed, 256,
                  1U << XDM_CORRUPTEDDATA,
                  0x0091U);

    assert(decoder.pool.used == static_usage);

    puts("Testing valid decoding without intervening RESET");

    check_recovery();

    puts("PASS: Nonfatal bitstream error recovery");

    assert(FXNS.ialg.algFree(
        (IALG_Handle)&obj,
        memTab) == LIBAVCDEC_VPAD_MEMRECS);

    assert(decoder.pool.active_allocations == 0);
    assert(vpad_pool_validate(&decoder.pool) == 0);

    puts("PASS: Complete memory recovery");
#ifdef LIBAVC_TEST_CACHE
    assert(cache_error_calls > 0);
    assert(cache_no_output_calls > 0);
    assert(cache_display_calls > 0);

    printf("Cache cleanup on errors: %u\n", cache_error_calls);
    printf("Cache cleanup on no-output calls: %u\n",
           cache_no_output_calls);
    printf("Displayed frames without extra cleanup: %u\n",
           cache_display_calls);

    assert(cache_calls ==
           cache_error_calls + cache_no_output_calls);

    puts("PASS: Output cache cleanup policy");
#endif

    puts("PASS: All XDAIS error and recovery tests");

    return EXIT_SUCCESS;
}
