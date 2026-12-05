#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"

#define WIDTH 320
#define HEIGHT 240
#define OUTPUT_SIZE (WIDTH * HEIGHT * 2)

static IVIDDEC2_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2;

static IALG_MemRec records[2];
static LIBAVCDEC_VPAD_Obj *obj;

static XDAS_Int8 input[256];
static XDAS_Int8 output[OUTPUT_SIZE];

static XDAS_Int8 *output_ptrs[1];
static XDAS_Int32 output_sizes[1];

static XDM1_BufDesc inBufs;
static XDM_BufDesc outBufs;
static IVIDDEC2_InArgs inArgs;
static IVIDDEC2_OutArgs outArgs;

static unsigned int tests;

#ifdef LIBAVC_TEST_CACHE
static unsigned int cache_calls;

void vpad_test_cache_wb_inv(void *addr, XDAS_Int32 size)
{
    (void)addr;
    (void)size;
    cache_calls++;
}
#endif

static void prepare_arguments(void)
{
    memset(&inBufs, 0, sizeof(inBufs));
    memset(&outBufs, 0, sizeof(outBufs));
    memset(&inArgs, 0, sizeof(inArgs));
    memset(&outArgs, 0xa5, sizeof(outArgs));

    memset(input, 0x5a, sizeof(input));
    memset(output, 0xa5, sizeof(output));

    inBufs.numBufs = 1;
    inBufs.descs[0].buf = input;
    inBufs.descs[0].bufSize = sizeof(input);

    output_ptrs[0] = output;
    output_sizes[0] = sizeof(output);

    outBufs.numBufs = 1;
    outBufs.bufs = output_ptrs;
    outBufs.bufSizes = output_sizes;

    inArgs.size = sizeof(inArgs);
    inArgs.numBytes = sizeof(input);
    inArgs.inputID = 1;

    outArgs.size = sizeof(outArgs);
}

static void check_result(const char *name,
                         IVIDDEC2_Handle handle,
                         XDM1_BufDesc *in,
                         XDM_BufDesc *out,
                         IVIDDEC2_InArgs *args,
                         int invalid)
{
    IVIDDEC2_OutArgs expected;
    size_t used = obj->decoder.pool.used;
    size_t allocations = obj->decoder.pool.total_allocations;
    size_t i;

    assert(fxns->process(handle, in, out, args, &outArgs) ==
           IVIDDEC2_EFAIL);

    memset(&expected, 0, sizeof(expected));
    expected.size = sizeof(expected);
    expected.outBufsInUseFlag = XDAS_FALSE;

    XDM_SETFATALERROR(expected.decodedBufs.extendedError);

    if(invalid)
        XDM_SETUNSUPPORTEDPARAM(
            expected.decodedBufs.extendedError);

    assert(memcmp(&expected, &outArgs, sizeof(expected)) == 0);

    for(i = 0; i < sizeof(input); i++)
        assert((unsigned char)input[i] == 0x5a);

    for(i = 0; i < sizeof(output); i++)
        assert((unsigned char)output[i] == 0xa5);

    assert(inBufs.descs[0].accessMask == 0);
    assert(obj->decoder.pool.used == used);
    assert(obj->decoder.pool.total_allocations == allocations);
    assert(obj->decoder.pool.failed_allocations == 0);
    assert(obj->decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    tests++;
    printf("PASS: %s\n", name);
}

#define HANDLE ((IVIDDEC2_Handle)obj)

#define CHECK(name, invalid)     check_result(name, HANDLE, &inBufs,                  &outBufs, &inArgs, invalid)

static void control(XDAS_Int32 command)
{
    IVIDDEC2_Status status;

    memset(&status, 0, sizeof(status));
    status.size = sizeof(status);

    assert(fxns->control(HANDLE, command, NULL, &status) ==
           IVIDDEC2_EOK);

    assert(status.extendedError == 0);
}

int main(void)
{
    IVIDDEC2_Params params = {
        sizeof(IVIDDEC2_Params),
        HEIGHT,
        WIDTH,
        30000,
        6000000,
        XDM_BYTE,
        XDM_YUV_422ILE
    };

    IVIDDEC2_OutArgs saved;
    IALG_MemRec returned[2];
    int i;

    memset(records, 0, sizeof(records));

    assert(fxns->ialg.algAlloc(
        (IALG_Params *)&params, NULL, records) == 2);

    for(i = 0; i < 2; i++)
        assert(posix_memalign(&records[i].base,
                             records[i].alignment,
                             records[i].size) == 0);

    memset(records[0].base, 0, records[0].size);

    obj = (LIBAVCDEC_VPAD_Obj *)records[0].base;
    ((IALG_Handle)obj)->fxns = &fxns->ialg;

    assert(fxns->ialg.algInit(
        (IALG_Handle)obj, records, NULL,
        (IALG_Params *)&params) == IALG_EOK);

    prepare_arguments();
    assert(fxns->process(HANDLE, &inBufs, &outBufs,
                         &inArgs, NULL) == IVIDDEC2_EFAIL);
    puts("PASS: NULL output arguments");

    prepare_arguments();
    outArgs.size = 0;
    memcpy(&saved, &outArgs, sizeof(saved));
    assert(fxns->process(HANDLE, &inBufs, &outBufs,
                         &inArgs, &outArgs) == IVIDDEC2_EFAIL);
    assert(memcmp(&saved, &outArgs, sizeof(saved)) == 0);
    puts("PASS: Invalid output argument size");

    prepare_arguments();
    check_result("NULL handle", NULL, &inBufs,
                 &outBufs, &inArgs, 1);

    prepare_arguments();
    obj->initialized = XDAS_FALSE;
    CHECK("Uninitialized decoder", 1);
    obj->initialized = XDAS_TRUE;

    prepare_arguments();
    check_result("NULL input arguments", HANDLE,
                 &inBufs, &outBufs, NULL, 1);

    prepare_arguments();
    inArgs.size = 0;
    CHECK("Invalid input argument size", 1);

    prepare_arguments();
    inArgs.inputID = 0;
    CHECK("Zero input ID", 1);

    prepare_arguments();
    inArgs.inputID = -1;
    CHECK("Negative input ID", 1);

    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_UNSET);

    prepare_arguments();
    inArgs.inputID = LIBAVCDEC_VPAD_PICTURE_ID_TAG;
    CHECK("Tagged ID with zero logical ID", 1);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_UNSET);

    obj->picture_id_mode = LIBAVCDEC_VPAD_ID_LEGACY;

    prepare_arguments();
    inArgs.inputID = LIBAVCDEC_VPAD_PICTURE_ID_TAG | 1U;
    CHECK("Tagged ID rejected in legacy mode", 1);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_LEGACY);

    control(XDM_RESET);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_UNSET);

    obj->picture_id_mode = LIBAVCDEC_VPAD_ID_TAGGED;

    prepare_arguments();
    CHECK("Legacy ID rejected in tagged mode", 1);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_TAGGED);

    control(XDM_FLUSH);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_TAGGED);

    prepare_arguments();
    inArgs.numBytes = 0;
    CHECK("Legacy drain ID rejected in tagged mode", 1);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_TAGGED);

    control(XDM_RESET);
    assert(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_UNSET);

    prepare_arguments();
    inArgs.numBytes = -1;
    CHECK("Negative input byte count", 1);

    prepare_arguments();
    inArgs.numBytes = 0;
    CHECK("Zero bytes before FLUSH", 1);

    prepare_arguments();
    check_result("NULL input descriptor", HANDLE,
                 NULL, &outBufs, &inArgs, 1);

    prepare_arguments();
    inBufs.numBufs = 0;
    CHECK("Zero input buffers", 1);

    prepare_arguments();
    inBufs.numBufs = 2;
    CHECK("Multiple input buffers", 1);

    prepare_arguments();
    inBufs.descs[0].buf = NULL;
    CHECK("NULL input buffer", 1);

    prepare_arguments();
    inBufs.descs[0].bufSize = 0;
    CHECK("Zero input capacity", 1);

    prepare_arguments();
    inBufs.descs[0].bufSize = -1;
    CHECK("Negative input capacity", 1);

    prepare_arguments();
    inArgs.numBytes = sizeof(input) + 1;
    CHECK("Input exceeds buffer capacity", 1);

    prepare_arguments();
    check_result("NULL output descriptor", HANDLE,
                 &inBufs, NULL, &inArgs, 1);

    prepare_arguments();
    outBufs.numBufs = 0;
    CHECK("Zero output buffers", 1);

    prepare_arguments();
    outBufs.numBufs = 2;
    CHECK("Multiple output buffers", 1);

    prepare_arguments();
    outBufs.bufs = NULL;
    CHECK("NULL output pointer array", 1);

    prepare_arguments();
    outBufs.bufSizes = NULL;
    CHECK("NULL output size array", 1);

    prepare_arguments();
    output_ptrs[0] = NULL;
    CHECK("NULL output buffer", 1);

    prepare_arguments();
    output_sizes[0] = -1;
    CHECK("Negative output capacity", 1);

    prepare_arguments();
    output_sizes[0] = OUTPUT_SIZE - 1;
    CHECK("Output capacity one byte too small", 1);

    control(XDM_FLUSH);

    prepare_arguments();
    CHECK("Compressed input rejected after FLUSH", 1);

    prepare_arguments();
    inArgs.numBytes = 0;
    output_sizes[0] = OUTPUT_SIZE - 1;
    CHECK("Insufficient drain output capacity", 1);

    control(XDM_RESET);

    prepare_arguments();
    inArgs.numBytes = 0;
    CHECK("Drain arguments rejected after RESET", 1);

    memset(returned, 0, sizeof(returned));

    assert(fxns->ialg.algFree(
        (IALG_Handle)obj, returned) == 2);

    assert(obj->decoder.pool.used == 0);
    assert(obj->decoder.pool.active_allocations == 0);
    assert(vpad_pool_validate(&obj->decoder.pool) == 0);

    prepare_arguments();
    CHECK("Process rejected after destruction", 1);

    free(records[1].base);
    free(records[0].base);

    printf("PASS: %u checked process validation cases\n", tests);
    puts("PASS: Output argument initialization");
    puts("PASS: Input and output buffers unchanged");
    puts("PASS: No additional memory allocations");
    puts("PASS: Complete memory recovery");
#ifdef LIBAVC_TEST_CACHE
    assert(cache_calls == 0);
    puts("PASS: No cache cleanup for rejected arguments");
#endif

    puts("PASS: All XDAIS process validation tests");

    return 0;
}
