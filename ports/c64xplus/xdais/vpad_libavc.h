#ifndef VPAD_LIBAVC_H
#define VPAD_LIBAVC_H

#include "ih264_typedefs.h"
#include "ih264d.h"
#include "vpad_mem_pool.h"

typedef struct
{
    VpadMemPool pool;
    iv_obj_t *handle;
    UWORD32 last_error;

} VpadLibavc;

int vpad_libavc_create(VpadLibavc *decoder,
                       void *memory,
                       size_t memory_size);

int vpad_libavc_destroy(VpadLibavc *decoder);

#endif
