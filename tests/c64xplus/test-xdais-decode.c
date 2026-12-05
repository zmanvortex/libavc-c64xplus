#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "libavcdec_vpad.h"

#ifndef WIDTH
#define WIDTH 320
#endif

#ifndef HEIGHT
#define HEIGHT 240
#endif

#ifndef EXPECTED_FRAMES
#define EXPECTED_FRAMES 150
#endif

#ifndef DECODE_PASSES
#define DECODE_PASSES 1
#endif

#define FRAME_SIZE (WIDTH * HEIGHT * 2)
#define OUTPUT_PITCH (((WIDTH + 15) & ~15) * 2)
#define OUTPUT_SIZE (OUTPUT_PITCH * HEIGHT)

static unsigned char memory[LIBAVCDEC_VPAD_POOL_LARGE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static unsigned char output[OUTPUT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static LIBAVCDEC_VPAD_Obj obj
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));
static IALG_MemRec memTab[LIBAVCDEC_VPAD_MEMRECS];
static unsigned int process_calls;
static int tagged_mode = 1;
static unsigned int picture_seen[EXPECTED_FRAMES + 1];

#define decoder (obj.decoder)
#define HANDLE ((IVIDDEC2_Handle)&obj)
#define FXNS LIBAVCDEC_VPAD_IVIDDEC2

static unsigned int output_frames;
static unsigned int flushed_frames;
static unsigned int access_units;
static double decode_seconds;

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

static int decode_call(unsigned char *data,
                       size_t size,
                       unsigned int timestamp,
                       int flushing,
                       FILE *out,
                       size_t *consumed)
{
    XDM1_BufDesc inBufs;
    XDM_BufDesc outBufs;
    IVIDDEC2_InArgs inArgs;
    IVIDDEC2_OutArgs outArgs;
    IVIDEO1_BufDesc *display;
    XDAS_Int8 *outPtr = (XDAS_Int8 *)output;
    XDAS_Int32 outSize = sizeof(output);
    XDAS_Int32 status;
    clock_t begin;
    unsigned int i;

    memset(&inBufs, 0, sizeof(inBufs));
    memset(&outBufs, 0, sizeof(outBufs));
    memset(&inArgs, 0, sizeof(inArgs));
    memset(&outArgs, 0xa5, sizeof(outArgs));
    memset(output, 0xa5, sizeof(output));

    inBufs.numBufs = 1;
    inBufs.descs[0].buf = (XDAS_Int8 *)data;
    inBufs.descs[0].bufSize = (XDAS_Int32)size;

    outBufs.numBufs = 1;
    outBufs.bufs = &outPtr;
    outBufs.bufSizes = &outSize;

    inArgs.size = sizeof(inArgs);
    inArgs.numBytes = (XDAS_Int32)size;
    process_calls++;
    if(tagged_mode)
        inArgs.inputID = (XDAS_Int32)(
            LIBAVCDEC_VPAD_PICTURE_ID_TAG |
            (flushing ? EXPECTED_FRAMES + process_calls : timestamp));
    else
        inArgs.inputID = (XDAS_Int32)process_calls;
    outArgs.size = sizeof(outArgs);

    begin = clock();

    status = FXNS.process(
        HANDLE,
        flushing ? NULL : &inBufs,
        &outBufs,
        &inArgs,
        &outArgs);

    decode_seconds +=
        (double)(clock() - begin) / CLOCKS_PER_SEC;

    if(status != IVIDDEC2_EOK ||
       outArgs.decodedBufs.extendedError != 0)
    {
        printf("Process failed: status=%ld XDM=0x%08lx native=0x%08x AU=%u\n",
               (long)status,
               (unsigned long)outArgs.decodedBufs.extendedError,
               decoder.last_error,
               timestamp);
        return -1;
    }

    if(outArgs.size != sizeof(outArgs) ||
       outArgs.bytesConsumed < 0 ||
       (size_t)outArgs.bytesConsumed > size ||
       outArgs.freeBufID[0] != inArgs.inputID ||
       outArgs.outBufsInUseFlag != XDAS_FALSE)
    {
        puts("Invalid process result or buffer ownership");
        return -1;
    }

    *consumed = (size_t)outArgs.bytesConsumed;

    for(i = 1; i < IVIDDEC2_MAX_IO_BUFFERS; i++)
    {
        if(outArgs.outputID[i] != 0 ||
           outArgs.freeBufID[i] != 0)
        {
            puts("Unexpected additional buffer ID");
            return -1;
        }
    }

    if(!flushing &&
       !XDM_ISACCESSMODE_READ(inBufs.descs[0].accessMask))
    {
        puts("Missing compressed input read access");
        return -1;
    }

    if(vpad_pool_validate(&decoder.pool) != 0 ||
       decoder.pool.failed_allocations != 0 ||
       decoder.pool.invalid_frees != 0)
    {
        puts("Memory pool failure");
        return -1;
    }

    display = &outArgs.displayBufs[0];

    if(outArgs.outputID[0] == 0)
    {
        if(display->numBufs != 0)
        {
            puts("Unexpected display descriptor without output");
            return -1;
        }

        for(i = 0; i < sizeof(output); i++)
        {
            if(output[i] != 0xa5)
            {
                puts("Output buffer modified without output ID");
                return -1;
            }
        }

        return flushing ? 1 : 0;
    }

    if(tagged_mode)
    {
        if(!((UWORD32)outArgs.outputID[0] &
             LIBAVCDEC_VPAD_PICTURE_ID_TAG))
        {
            puts("Missing displayed picture ID tag");
            return -1;
        }

        outArgs.outputID[0] = (XDAS_Int32)(
            (UWORD32)outArgs.outputID[0] &
            LIBAVCDEC_VPAD_PICTURE_ID_MASK);

        if(outArgs.outputID[0] <= 0 ||
           outArgs.outputID[0] > (XDAS_Int32)access_units ||
           outArgs.outputID[0] > EXPECTED_FRAMES)
        {
            puts("Invalid displayed picture ID");
            return -1;
        }

        if(picture_seen[outArgs.outputID[0]]++)
        {
            puts("Duplicate displayed picture ID");
            return -1;
        }
    }
    else if(outArgs.outputID[0] != inArgs.inputID)
    {
        puts("Invalid legacy output buffer ID");
        return -1;
    }

    if(
       display->numBufs != 1 ||
       display->frameWidth != WIDTH ||
       display->frameHeight != HEIGHT ||
       display->framePitch != OUTPUT_PITCH ||
       display->bufDesc[0].buf != outPtr ||
       display->bufDesc[0].bufSize != OUTPUT_SIZE ||
       display->chromaFormat != XDM_YUV_422ILE ||
       display->contentType != IVIDEO_PROGRESSIVE ||
       display->frameStatus != IVIDEO_FRAME_NOERROR ||
       display->frameType != IVIDEO_NA_FRAME ||
       !XDM_ISACCESSMODE_WRITE(display->bufDesc[0].accessMask))
    {
        puts("Invalid XDAIS display descriptor");
        return -1;
    }

    /* Write visible pixels only, excluding row padding. */
    for(i = 0; i < HEIGHT; i++)
    {
        if(fwrite(output + i * OUTPUT_PITCH,
                  1, WIDTH * 2, out) != WIDTH * 2)
            return -1;
    }

    output_frames++;

    if(flushing)
        flushed_frames++;

    if(tagged_mode)
        printf("Picture ID: %ld\n",
               (long)outArgs.outputID[0]);
    else
        printf("Legacy buffer ID: %ld\n",
               (long)outArgs.outputID[0]);

    return 0;
}

int main(int argc, char **argv)
{
    FILE *in = NULL;
    FILE *out = NULL;
    unsigned char *data = NULL;
    long length;
    size_t size, pos, end, consumed;
    int result;
    int exit_code = EXIT_FAILURE;
    int created = 0;
    unsigned int flush_calls;
    unsigned int pass;

    IVIDDEC2_Params params;
    IVIDDEC2_Status controlStatus;

    if(argc != 3)
    {
        printf("Usage: %s input.h264 output.uyvy\n", argv[0]);
        return EXIT_FAILURE;
    }

    in = fopen(argv[1], "rb");
    if(!in)
        goto cleanup;

    if(fseek(in, 0, SEEK_END) != 0)
        goto cleanup;

    length = ftell(in);
    if(length <= 0 || length > 16 * 1024 * 1024)
        goto cleanup;

    size = (size_t)length;
    rewind(in);

    data = calloc(1, size + 128);
    if(!data || fread(data, 1, size, in) != size)
        goto cleanup;

    out = fopen(argv[2], "wb");
    if(!out)
        goto cleanup;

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

    result = FXNS.ialg.algAlloc(
        (const IALG_Params *)&params, NULL, memTab);

    if(result != LIBAVCDEC_VPAD_MEMRECS ||
       memTab[0].size > sizeof(obj) ||
       memTab[1].size > sizeof(memory))
    {
        puts("XDAIS allocation requirements failed");
        goto cleanup;
    }

    memTab[0].base = &obj;
    memTab[1].base = memory;
    obj.alg.fxns = &FXNS.ialg;

    result = FXNS.ialg.algInit(
        (IALG_Handle)&obj, memTab, NULL,
        (const IALG_Params *)&params);

    if(result != IALG_EOK)
    {
        puts("XDAIS initialization failed");
        goto cleanup;
    }

    created = 1;

    printf("Input bytes: %zu\n", size);
    printf("Static pool usage: %zu bytes\n", decoder.pool.used);

    if(find_aud(data, size, 0) != 0)
    {
        printf("Expected initial access unit delimiter\n");
        goto cleanup;
    }

#ifdef TEST_PENDING_RESET
    puts("\n=== RESET WITH PENDING PICTURES ===");

    tagged_mode = 1;
    pos = 0;

    for(access_units = 1; access_units <= 2; access_units++)
    {
        end = find_aud(data, size, pos + 4);

        while(pos < end)
        {
            result = decode_call(
                data + pos, end - pos,
                EXPECTED_FRAMES + 100 + access_units,
                0, out, &consumed);

            if(result != 0 ||
               consumed == 0 ||
               consumed > end - pos ||
               output_frames != 0)
            {
                puts("Unexpected result during pending picture test");
                goto cleanup;
            }

            pos += consumed;
        }
    }

    if(obj.picture_id_mode != LIBAVCDEC_VPAD_ID_TAGGED)
    {
        puts("Tagged mode was not established");
        goto cleanup;
    }

    puts("PASS: Two access units submitted without displayed output");

    memset(&controlStatus, 0, sizeof(controlStatus));
    controlStatus.size = sizeof(controlStatus);

    if(FXNS.control(HANDLE, XDM_RESET, NULL,
                    &controlStatus) != IVIDDEC2_EOK ||
       controlStatus.extendedError != 0 ||
       obj.picture_id_mode != LIBAVCDEC_VPAD_ID_UNSET ||
       decoder.pool.failed_allocations != 0 ||
       decoder.pool.invalid_frees != 0 ||
       vpad_pool_validate(&decoder.pool) != 0)
    {
        puts("RESET with pending pictures failed");
        goto cleanup;
    }

    puts("PASS: RESET without draining pending pictures");
#endif

    for(pass = 0; pass < DECODE_PASSES; pass++)
    {
        printf("\n=== DECODE PASS %u OF %u ===\n",
               pass + 1, (unsigned)DECODE_PASSES);

        if(pass != 0)
        {
            memset(&controlStatus, 0, sizeof(controlStatus));
            controlStatus.size = sizeof(controlStatus);

            if(FXNS.control(HANDLE, XDM_RESET, NULL,
                            &controlStatus) != IVIDDEC2_EOK ||
               controlStatus.extendedError != 0)
            {
                puts("XDAIS RESET control failed");
                goto cleanup;
            }

            puts("PASS: RESET between decode passes");
        }

#ifdef ALTERNATE_ID_MODES
        tagged_mode = ((pass % 2) == 0);
#endif

        printf("Picture ID mode: %s\n",
               tagged_mode ? "TAGGED" : "LEGACY");

        output_frames = 0;
        flushed_frames = 0;
        access_units = 0;
        process_calls = 0;
        memset(picture_seen, 0, sizeof(picture_seen));
        decode_seconds = 0;

        pos = 0;

        while(pos < size)
        {
            end = find_aud(data, size, pos + 4);

            access_units++;

            while(pos < end)
            {
                result = decode_call(data + pos, end - pos,
                                     access_units, 0, out, &consumed);

                if(result != 0)
                    goto cleanup;

                if(consumed == 0 || consumed > end - pos)
                {
                    printf("Invalid input consumption: %zu of %zu\n",
                           consumed, end - pos);
                    goto cleanup;
                }

                pos += consumed;
            }
        }

        printf("\n=== FLUSH ===\n");

        memset(&controlStatus, 0, sizeof(controlStatus));
        controlStatus.size = sizeof(controlStatus);

        if(FXNS.control(HANDLE, XDM_FLUSH, NULL,
                        &controlStatus) != IVIDDEC2_EOK)
        {
            puts("XDAIS FLUSH control failed");
            goto cleanup;
        }

        for(flush_calls = 0; flush_calls < 64; flush_calls++)
        {
            result = decode_call(NULL, 0, 0, 1, out, &consumed);

            if(result == 1)
                break;

            if(result != 0)
                goto cleanup;
        }

        if(flush_calls == 64)
        {
            printf("Flush iteration limit exceeded\n");
            goto cleanup;
        }

        printf("\n=== DECODE SUMMARY ===\n");
        printf("Access units: %u\n", access_units);
        printf("Process calls: %u\n", process_calls);
        printf("Output frames: %u\n", output_frames);
        printf("Flushed frames: %u\n", flushed_frames);
        printf("Output bytes: %zu\n",
               (size_t)output_frames * FRAME_SIZE);
        printf("Decode CPU seconds: %.3f\n", decode_seconds);

        if(decode_seconds > 0)
            printf("Decode FPS: %.2f\n",
                   output_frames / decode_seconds);

        printf("Current pool usage: %zu bytes\n", decoder.pool.used);
        printf("Peak pool usage: %zu bytes\n", decoder.pool.peak_used);
        printf("Active allocations: %u\n", decoder.pool.active_allocations);
        printf("Failed allocations: %u\n", decoder.pool.failed_allocations);
        printf("Invalid frees: %u\n", decoder.pool.invalid_frees);

        if(access_units != EXPECTED_FRAMES ||
           output_frames != EXPECTED_FRAMES ||
           decoder.pool.failed_allocations != 0 ||
           decoder.pool.invalid_frees != 0)
            goto cleanup;

        printf("PASS: Decode pass %u\n", pass + 1);
    }

    exit_code = EXIT_SUCCESS;

cleanup:

    if(created)
    {
        result = FXNS.ialg.algFree(
            (IALG_Handle)&obj, memTab);

        if(result == LIBAVCDEC_VPAD_MEMRECS &&
           decoder.pool.active_allocations == 0 &&
           vpad_pool_validate(&decoder.pool) == 0)
            result = 0;
        else
            result = -1;

        printf("\n=== DELETE ===\n");
        printf("DELETE result: %d\n", result);
        printf("Remaining allocations: %u\n",
               decoder.pool.active_allocations);
        printf("Available pool memory: %zu bytes\n",
               vpad_pool_available(&decoder.pool));
        printf("Pool validation: %d\n",
               vpad_pool_validate(&decoder.pool));

        if(result != 0)
            exit_code = EXIT_FAILURE;
    }

    if(in)
        fclose(in);

    if(out && fclose(out) != 0)
        exit_code = EXIT_FAILURE;

    free(data);

    printf("\n%s: H.264 decode test\n",
           exit_code == EXIT_SUCCESS ? "PASS" : "FAIL");

    return exit_code;
}
