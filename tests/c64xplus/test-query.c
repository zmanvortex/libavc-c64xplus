#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vpad_libavc.h"

int main(void)
{
    VpadLibavc decoder;
    ih264d_ctl_getstatus_op_t status;
    ih264d_ctl_getbufinfo_op_t info;
    void *memory = NULL;
    size_t allocations;
    size_t used;
    unsigned int i;

    assert(posix_memalign(&memory, VPAD_POOL_ALIGNMENT,
                         VPAD_POOL_DEFAULT_SIZE) == 0);

    assert(vpad_libavc_create(&decoder, memory,
                             VPAD_POOL_DEFAULT_SIZE) == 0);

    allocations = decoder.pool.total_allocations;
    used = decoder.pool.used;

    for(i = 0; i < 1000; i++)
    {
        assert(vpad_libavc_get_status(&decoder, &status) == 0);
        assert(vpad_libavc_get_buf_info(&decoder, &info) == 0);

        assert(status.s_ivd_ctl_getstatus_op_t.u4_pic_wd == 0);
        assert(status.s_ivd_ctl_getstatus_op_t.u4_pic_ht == 0);

        assert(status.s_ivd_ctl_getstatus_op_t.e_output_chroma_format
               == IV_YUV_422ILE);

        assert(info.s_ivd_ctl_getbufinfo_op_t.u4_min_num_in_bufs == 1);
        assert(info.s_ivd_ctl_getbufinfo_op_t.u4_min_num_out_bufs == 1);
        assert(info.s_ivd_ctl_getbufinfo_op_t.u4_num_disp_bufs == 1);

        assert(info.s_ivd_ctl_getbufinfo_op_t.u4_min_in_buf_size[0]
               == 256000);
        assert(info.s_ivd_ctl_getbufinfo_op_t.u4_min_out_buf_size[0]
               == 0);

        assert(decoder.pool.total_allocations == allocations);
        assert(decoder.pool.used == used);
        assert(vpad_pool_validate(&decoder.pool) == 0);
    }

    printf("GETSTATUS: PASS\n");
    printf("GETBUFINFO: PASS\n");
    printf("Repeated queries: PASS (1000 iterations)\n");
    printf("Memory allocation stability: PASS\n");

    assert(vpad_libavc_get_status(NULL, &status) == -1);
    assert(vpad_libavc_get_status(&decoder, NULL) == -1);
    assert(vpad_libavc_get_buf_info(NULL, &info) == -1);
    assert(vpad_libavc_get_buf_info(&decoder, NULL) == -1);

    printf("Invalid arguments: PASS\n");

    assert(vpad_libavc_destroy(&decoder) == 0);
    assert(decoder.handle == NULL);
    assert(decoder.pool.used == 0);
    assert(decoder.pool.active_allocations == 0);
    assert(decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&decoder.pool) == 0);
    assert(vpad_pool_available(&decoder.pool) ==
           VPAD_POOL_DEFAULT_SIZE - VPAD_POOL_ALIGNMENT);

    assert(vpad_libavc_get_status(&decoder, &status) == -1);
    assert(vpad_libavc_get_buf_info(&decoder, &info) == -1);

    printf("Post-destroy queries: PASS\n");
    printf("Memory pool recovery: PASS\n");

    free(memory);

    printf("ALL QUERY TESTS PASSED\n");
    return 0;
}
