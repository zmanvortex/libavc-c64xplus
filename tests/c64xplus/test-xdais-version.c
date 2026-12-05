#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libavcdec_vpad.h"

static IVIDDEC2_Fxns *fxns = &LIBAVCDEC_VPAD_IVIDDEC2;

int main(void)
{
    IALG_MemRec records[2];
    IALG_MemRec returned[2];
    IALG_Handle handle;
    LIBAVCDEC_VPAD_Obj *obj;
    IVIDDEC2_Status status;
    char reference[1024];
    char buffer[1024];
    size_t required;
    size_t initial_used;
    size_t initial_allocations;
    size_t n, j;
    int i;

    memset(records, 0, sizeof(records));

    assert(fxns->ialg.algAlloc(NULL, NULL, records) == 2);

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
        handle, records, NULL, NULL) == IALG_EOK);

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    initial_used = obj->decoder.pool.used;
    initial_allocations = obj->decoder.pool.total_allocations;

    assert(vpad_libavc_get_version(
        &obj->decoder, reference, sizeof(reference)) == 0);

    assert(strlen(reference) +
           sizeof(LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY) <=
           sizeof(reference));

    strcat(reference, LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY);

    required = strlen(reference) + 1;
    assert(required > 1 && required < sizeof(reference));

    memset(&status, 0, sizeof(status));
    status.size = sizeof(status);
    status.data.buf = (XDAS_Int8 *)buffer;
    status.data.bufSize = sizeof(buffer);

    memset(buffer, 0xa5, sizeof(buffer));

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_GETVERSION, NULL, &status) == XDM_EOK);

    assert(status.extendedError == 0);
    assert(XDM_ISACCESSMODE_WRITE(status.data.accessMask));
    assert(!XDM_ISACCESSMODE_READ(status.data.accessMask));
    assert(status.data.buf == (XDAS_Int8 *)buffer);
    assert(status.data.bufSize == sizeof(buffer));
    assert(memcmp(buffer, reference, required) == 0);

    printf("Version: %s\n", buffer);
    printf("Required buffer size: %zu bytes\n", required);

    puts("PASS: XDAIS version matches native version with capability marker");
    puts("PASS: Correct write access mask");

    memset(buffer, 0xa5, sizeof(buffer));
    status.data.bufSize = required;
    status.data.accessMask = 0;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_GETVERSION, NULL, &status) == XDM_EOK);

    assert(status.extendedError == 0);
    assert(memcmp(buffer, reference, required) == 0);
    assert(XDM_ISACCESSMODE_WRITE(status.data.accessMask));
    assert(status.data.bufSize == (XDAS_Int32)required);

    for(j = required; j < sizeof(buffer); j++)
        assert((unsigned char)buffer[j] == 0xa5);

    puts("PASS: Exact-size buffer and boundary protection");

    for(n = 1; n < required; n++)
    {
        memset(buffer, 0xa5, sizeof(buffer));
        status.data.bufSize = n;
        status.data.accessMask = 0;

        assert(fxns->control(
            (IVIDDEC2_Handle)obj,
            XDM_GETVERSION, NULL, &status) == XDM_EFAIL);

        assert(XDM_ISUNSUPPORTEDPARAM(status.extendedError));
        assert(!XDM_ISFATALERROR(status.extendedError));
        assert(status.data.accessMask == 0);
        assert(status.data.buf == (XDAS_Int8 *)buffer);
        assert(status.data.bufSize == (XDAS_Int32)n);

        for(j = 0; j < sizeof(buffer); j++)
            assert((unsigned char)buffer[j] == 0xa5);
    }

    puts("PASS: All insufficient buffer sizes rejected");
    puts("PASS: Destination and descriptor unchanged on failure");
    puts("PASS: Insufficient buffers produce nonfatal errors");

    status.data.buf = NULL;
    status.data.bufSize = sizeof(buffer);
    status.data.accessMask = 0;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_GETVERSION, NULL, &status) == XDM_EFAIL);

    assert(XDM_ISUNSUPPORTEDPARAM(status.extendedError));

    status.data.buf = (XDAS_Int8 *)buffer;
    status.data.bufSize = 0;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_GETVERSION, NULL, &status) == XDM_EFAIL);

    assert(XDM_ISUNSUPPORTEDPARAM(status.extendedError));

    status.data.bufSize = -1;

    assert(fxns->control(
        (IVIDDEC2_Handle)obj,
        XDM_GETVERSION, NULL, &status) == XDM_EFAIL);

    assert(XDM_ISUNSUPPORTEDPARAM(status.extendedError));
    assert(status.data.accessMask == 0);

    puts("PASS: Invalid destination arguments rejected");

    status.data.bufSize = sizeof(buffer);

    for(i = 0; i < 1000; i++)
    {
        memset(buffer, 0xa5, sizeof(buffer));
        status.data.accessMask = 0;
        status.extendedError = -1;

        assert(fxns->control(
            (IVIDDEC2_Handle)obj,
            XDM_GETVERSION, NULL, &status) == XDM_EOK);

        assert(status.extendedError == 0);
        assert(obj->decoder.last_error == 0);
        assert(XDM_ISACCESSMODE_WRITE(status.data.accessMask));
        assert(!XDM_ISACCESSMODE_READ(status.data.accessMask));
        assert(status.data.buf == (XDAS_Int8 *)buffer);
        assert(status.data.bufSize == sizeof(buffer));
        assert(memcmp(buffer, reference, required) == 0);

        assert(obj->decoder.pool.used == initial_used);
        assert(obj->decoder.pool.total_allocations ==
               initial_allocations);
        assert(obj->decoder.pool.active_allocations == 31);
        assert(obj->decoder.pool.failed_allocations == 0);
        assert(obj->decoder.pool.invalid_frees == 0);
        assert(vpad_pool_validate(&obj->decoder.pool) == 0);
    }

    puts("PASS: 1000 repeated XDAIS version queries");
    puts("PASS: Error recovery after successful query");
    puts("PASS: No additional memory allocations");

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
        XDM_GETVERSION, NULL, &status) == XDM_EFAIL);

    assert(XDM_ISFATALERROR(status.extendedError));

    puts("PASS: Version query rejected after destruction");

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

    puts("PASS: Complete memory recovery");
    puts("PASS: All XDAIS GETVERSION tests");

    return 0;
}
