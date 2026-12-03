#include "libavcdec_vpad.h"

static const IVIDDEC2_Params default_params =
{
    sizeof(IVIDDEC2_Params),
    LIBAVCDEC_VPAD_MAX_HEIGHT,
    LIBAVCDEC_VPAD_MAX_WIDTH,
    LIBAVCDEC_VPAD_MAX_FRAMERATE,
    LIBAVCDEC_VPAD_MAX_BITRATE,
    XDM_BYTE,
    XDM_YUV_422ILE
};

static const IVIDDEC2_DynamicParams default_dynamic_params =
{
    sizeof(IVIDDEC2_DynamicParams),
    XDM_DECODE_AU,
    0,
    IVIDEO_NO_SKIP,
    IVIDDEC2_DISPLAY_ORDER,
    XDAS_TRUE,
    XDAS_FALSE
};

static int validate_params(const IVIDDEC2_Params *params)
{
    if(params->size != sizeof(IVIDDEC2_Params))
        return 0;

    if(params->maxWidth <= 0 ||
       params->maxWidth > LIBAVCDEC_VPAD_MAX_WIDTH ||
       params->maxHeight <= 0 ||
       params->maxHeight > LIBAVCDEC_VPAD_MAX_HEIGHT)
        return 0;

    if((params->maxWidth & 1) ||
       (params->maxHeight & 1))
        return 0;

    if(params->maxFrameRate <= 0 ||
       params->maxFrameRate > LIBAVCDEC_VPAD_MAX_FRAMERATE ||
       params->maxBitRate <= 0 ||
       params->maxBitRate > LIBAVCDEC_VPAD_MAX_BITRATE)
        return 0;

    if(params->dataEndianness != XDM_BYTE ||
       params->forceChromaFormat != XDM_YUV_422ILE)
        return 0;

    return 1;
}

static int validate_dynamic_params(
    const IVIDDEC2_DynamicParams *params)
{
    if(params == NULL ||
       params->size != sizeof(IVIDDEC2_DynamicParams))
        return 0;

    if(params->decodeHeader != XDM_DECODE_AU ||
       params->displayWidth != 0 ||
       params->frameSkipMode != IVIDEO_NO_SKIP ||
       params->frameOrder != IVIDDEC2_DISPLAY_ORDER ||
       params->mbDataFlag != XDAS_FALSE)
        return 0;

    if(params->newFrameFlag != XDAS_TRUE &&
       params->newFrameFlag != XDAS_FALSE)
        return 0;

    return 1;
}

static size_t get_pool_size(const IVIDDEC2_Params *params)
{
    if(params->maxWidth <= 320 &&
       params->maxHeight <= 240)
        return LIBAVCDEC_VPAD_POOL_SMALL;

    if(params->maxWidth <= 640 &&
       params->maxHeight <= 360)
        return LIBAVCDEC_VPAD_POOL_MEDIUM;

    return LIBAVCDEC_VPAD_POOL_LARGE;
}

static Int algNumAlloc(Void)
{
    return LIBAVCDEC_VPAD_MEMRECS;
}

static Int algAlloc(const IALG_Params *params,
                    IALG_Fxns **parentFxns,
                    IALG_MemRec *memTab)
{
    const IVIDDEC2_Params *video_params;

    video_params = params ?
        (const IVIDDEC2_Params *)params : &default_params;

    if(!validate_params(video_params))
        return IALG_EFAIL;

    if(parentFxns)
        *parentFxns = NULL;

    memTab[0].size = sizeof(LIBAVCDEC_VPAD_Obj);
    memTab[0].alignment = VPAD_POOL_ALIGNMENT;
    memTab[0].space = IALG_EXTERNAL;
    memTab[0].attrs = IALG_PERSIST;

    memTab[1].size = get_pool_size(video_params);
    memTab[1].alignment = VPAD_POOL_ALIGNMENT;
    memTab[1].space = IALG_EXTERNAL;
    memTab[1].attrs = IALG_PERSIST;

    return LIBAVCDEC_VPAD_MEMRECS;
}

static Int algInit(IALG_Handle handle,
                   const IALG_MemRec *memTab,
                   IALG_Handle parent,
                   const IALG_Params *params)
{
    LIBAVCDEC_VPAD_Obj *obj;
    const IVIDDEC2_Params *video_params;

    (void)parent;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    video_params = params ?
        (const IVIDDEC2_Params *)params : &default_params;

    if(handle == NULL ||
       memTab == NULL ||
       memTab[0].base != (void *)handle ||
       memTab[0].size < sizeof(LIBAVCDEC_VPAD_Obj))
        return IALG_EFAIL;

    obj->initialized = XDAS_FALSE;
    obj->flushing = XDAS_FALSE;

    obj->pool_base = memTab[1].base;
    obj->pool_size = memTab[1].size;

    if(!validate_params(video_params))
        return IALG_EFAIL;

    if(obj->pool_base == NULL ||
       obj->pool_size < get_pool_size(video_params))
        return IALG_EFAIL;

    obj->params = *video_params;
    obj->dynamic_params = default_dynamic_params;

    if(vpad_libavc_create(&obj->decoder,
                          obj->pool_base,
                          obj->pool_size) != 0)
        return IALG_EFAIL;

    obj->initialized = XDAS_TRUE;

    return IALG_EOK;
}

static Int algFree(IALG_Handle handle,
                   IALG_MemRec *memTab)
{
    LIBAVCDEC_VPAD_Obj *obj;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    if(obj->initialized)
    {
        vpad_libavc_destroy(&obj->decoder);
        obj->initialized = XDAS_FALSE;
    }

    obj->flushing = XDAS_FALSE;

    memTab[0].base = (void *)handle;
    memTab[0].size = sizeof(LIBAVCDEC_VPAD_Obj);
    memTab[0].alignment = VPAD_POOL_ALIGNMENT;
    memTab[0].space = IALG_EXTERNAL;
    memTab[0].attrs = IALG_PERSIST;

    memTab[1].base = obj->pool_base;
    memTab[1].size = obj->pool_size;
    memTab[1].alignment = VPAD_POOL_ALIGNMENT;
    memTab[1].space = IALG_EXTERNAL;
    memTab[1].attrs = IALG_PERSIST;

    return LIBAVCDEC_VPAD_MEMRECS;
}

static XDAS_Int32 process(IVIDDEC2_Handle handle,
                          XDM1_BufDesc *inBufs,
                          XDM_BufDesc *outBufs,
                          IVIDDEC2_InArgs *inArgs,
                          IVIDDEC2_OutArgs *outArgs)
{
    (void)handle;
    (void)inBufs;
    (void)outBufs;
    (void)inArgs;
    (void)outArgs;

    return IVIDDEC2_EFAIL;
}

static XDAS_Int32 control(IVIDDEC2_Handle handle,
                          IVIDDEC2_Cmd cmd,
                          IVIDDEC2_DynamicParams *params,
                          IVIDDEC2_Status *status)
{
    LIBAVCDEC_VPAD_Obj *obj;
    const IVIDDEC2_DynamicParams *requested;

    if(status == NULL ||
       status->size != sizeof(IVIDDEC2_Status))
        return XDM_EFAIL;

    status->extendedError = 0;

    obj = (LIBAVCDEC_VPAD_Obj *)handle;

    if(obj == NULL || !obj->initialized)
    {
        XDM_SETFATALERROR(status->extendedError);
        return XDM_EFAIL;
    }

    switch(cmd)
    {
        case XDM_SETPARAMS:
            requested = params;
            break;

        case XDM_SETDEFAULT:
            requested = &default_dynamic_params;
            break;

        default:
            return XDM_EUNSUPPORTED;
    }

    if(!validate_dynamic_params(requested))
    {
        XDM_SETUNSUPPORTEDPARAM(status->extendedError);
        return XDM_EFAIL;
    }

    if(vpad_libavc_configure(&obj->decoder,
                             IVD_DECODE_FRAME,
                             0,
                             IVD_DISPLAY_FRAME_OUT) != 0)
    {
        XDM_SETFATALERROR(status->extendedError);
        return XDM_EFAIL;
    }

    obj->dynamic_params = *requested;

    return XDM_EOK;
}

#define LIBAVCDEC_VPAD_IALGFXNS \
    { \
        (Void *)&LIBAVCDEC_VPAD_IALG, \
        NULL, \
        algAlloc, \
        NULL, \
        NULL, \
        algFree, \
        algInit, \
        NULL, \
        algNumAlloc \
    }

IVIDDEC2_Fxns LIBAVCDEC_VPAD_IVIDDEC2 =
{
    LIBAVCDEC_VPAD_IALGFXNS,
    process,
    control
};

#if defined(__TI_COMPILER_VERSION__) && !defined(__TI_EABI__)
asm("_LIBAVCDEC_VPAD_IALG .set _LIBAVCDEC_VPAD_IVIDDEC2");
#else
IALG_Fxns LIBAVCDEC_VPAD_IALG = LIBAVCDEC_VPAD_IALGFXNS;
#endif
