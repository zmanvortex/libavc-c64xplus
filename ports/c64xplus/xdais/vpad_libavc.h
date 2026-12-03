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

int vpad_libavc_configure(VpadLibavc *decoder,
                         IVD_VIDEO_DECODE_MODE_T decode_mode,
                         UWORD32 display_width,
                         IVD_DISPLAY_FRAME_OUT_MODE_T output_mode);

int vpad_libavc_get_status(
    VpadLibavc *decoder,
    ih264d_ctl_getstatus_op_t *status);

int vpad_libavc_get_buf_info(
    VpadLibavc *decoder,
    ih264d_ctl_getbufinfo_op_t *info);

int vpad_libavc_reset(VpadLibavc *decoder);

int vpad_libavc_flush(VpadLibavc *decoder);

int vpad_libavc_set_limits(VpadLibavc *decoder,
                          UWORD32 max_width,
                          UWORD32 max_height);

int vpad_libavc_get_version(VpadLibavc *decoder,
                           char *buffer,
                           size_t buffer_size);

int vpad_libavc_destroy(VpadLibavc *decoder);

#endif
