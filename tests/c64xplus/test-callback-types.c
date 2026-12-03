#include "ih264_typedefs.h"
#include "ih264d.h"
#include "vpad_mem_pool.h"

void test_callbacks(ivd_create_ip_t *params, VpadMemPool *pool)
{
    params->pf_aligned_alloc = vpad_pool_alloc;
    params->pf_aligned_free = vpad_pool_free;
    params->pv_mem_ctxt = pool;
}
