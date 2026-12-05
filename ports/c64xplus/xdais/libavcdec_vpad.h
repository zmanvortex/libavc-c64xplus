#ifndef LIBAVCDEC_VPAD_H
#define LIBAVCDEC_VPAD_H

#include <xdc/std.h>
#include <ti/xdais/ialg.h>
#include <ti/xdais/dm/ividdec2.h>

#include "vpad_libavc.h"

#define LIBAVCDEC_VPAD_MAX_WIDTH       720
#define LIBAVCDEC_VPAD_MAX_HEIGHT      480
#define LIBAVCDEC_VPAD_MAX_FRAMERATE   30000
#define LIBAVCDEC_VPAD_MAX_BITRATE     6000000

/*
 * Tagged picture ID protocol.
 * Untagged input IDs retain legacy caller-buffer semantics.
 * Tagged input IDs identify logical pictures independently
 * of the physical output buffer.
 */
#define LIBAVCDEC_VPAD_PICTURE_ID_TAG  0x40000000U
#define LIBAVCDEC_VPAD_PICTURE_ID_MASK 0x3FFFFFFFU
#define LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY ";VPAD_PICTURE_ID_V2"


typedef enum
{
    LIBAVCDEC_VPAD_ID_UNSET = 0,
    LIBAVCDEC_VPAD_ID_LEGACY,
    LIBAVCDEC_VPAD_ID_TAGGED
} LIBAVCDEC_VPAD_IdMode;

#define LIBAVCDEC_VPAD_MEMRECS         2
#define LIBAVCDEC_VPAD_POOL_SMALL      (8U * 1024U * 1024U)
#define LIBAVCDEC_VPAD_POOL_MEDIUM     (16U * 1024U * 1024U)
#define LIBAVCDEC_VPAD_POOL_LARGE      (20U * 1024U * 1024U)

typedef struct
{
    IALG_Obj alg;

    VpadLibavc decoder;

    void *pool_base;
    size_t pool_size;

    IVIDDEC2_Params params;
    IVIDDEC2_DynamicParams dynamic_params;

    XDAS_Bool initialized;
    XDAS_Bool flushing;
    LIBAVCDEC_VPAD_IdMode picture_id_mode;

} LIBAVCDEC_VPAD_Obj;

extern IVIDDEC2_Fxns LIBAVCDEC_VPAD_IVIDDEC2;
extern IALG_Fxns LIBAVCDEC_VPAD_IALG;

#endif
