#include <string.h>
#include "libavcdec_vpad.h"
#include "ih264d_error_handler.h"

#if defined(__TI_COMPILER_VERSION__)
#include <ti/sdo/ce/osal/Memory.h>
#elif defined(LIBAVC_TEST_CACHE)
extern void vpad_test_cache_wb_inv(void *addr, XDAS_Int32 size);
#endif

/*
 * Return an unpublished output buffer without leaving dirty
 * DSP cache lines associated with caller-owned memory.
 */
static void cleanup_output_cache(void *addr, XDAS_Int32 size)
{
#if defined(__TI_COMPILER_VERSION__)
    Memory_cacheWbInv(addr, size);
#elif defined(LIBAVC_TEST_CACHE)
    vpad_test_cache_wb_inv(addr, size);
#else
    (void)addr;
    (void)size;
#endif
}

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

/*
 * DM6446 hardware resizer requires a 32-byte-aligned UYVY pitch.
 * Preserve visible dimensions while padding the output row stride.
 */
static UWORD32 output_stride_pixels(
    const LIBAVCDEC_VPAD_Obj *obj)
{
    return ((UWORD32)obj->params.maxWidth + 15U) & ~15U;
}

static XDAS_Int32 output_buffer_size(
    const LIBAVCDEC_VPAD_Obj *obj)
{
    return (XDAS_Int32)(output_stride_pixels(obj) *
                        (UWORD32)obj->params.maxHeight * 2U);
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
    obj->picture_id_mode = LIBAVCDEC_VPAD_ID_UNSET;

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

    if(vpad_libavc_set_limits(&obj->decoder,
                              (UWORD32)obj->params.maxWidth,
                              (UWORD32)obj->params.maxHeight) != 0)
    {
        vpad_libavc_destroy(&obj->decoder);
        return IALG_EFAIL;
    }

    if(vpad_libavc_configure(&obj->decoder,
                             IVD_DECODE_FRAME,
                             output_stride_pixels(obj),
                             IVD_DISPLAY_FRAME_OUT) != 0)
    {
        vpad_libavc_destroy(&obj->decoder);
        return IALG_EFAIL;
    }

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
    obj->picture_id_mode = LIBAVCDEC_VPAD_ID_UNSET;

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

/*
 * Translate native libavc error flags into legacy XDM flags.
 * Native codec-specific details remain in decoder.last_error.
 */
static XDAS_Int32 translate_decode_error(UWORD32 native_error)
{
    XDAS_Int32 error = 0;
    UWORD32 detail = native_error & 0xffU;

    if(native_error & (1U << IVD_APPLIEDCONCEALMENT))
        XDM_SETAPPLIEDCONCEALMENT(error);

    if(native_error & (1U << IVD_INSUFFICIENTDATA))
        XDM_SETINSUFFICIENTDATA(error);

    if(native_error & (1U << IVD_CORRUPTEDDATA))
        XDM_SETCORRUPTEDDATA(error);

    if(native_error & (1U << IVD_CORRUPTEDHEADER))
        XDM_SETCORRUPTEDHEADER(error);

    if(native_error & (1U << IVD_UNSUPPORTEDINPUT))
        XDM_SETUNSUPPORTEDINPUT(error);

    if(native_error & (1U << IVD_UNSUPPORTEDPARAM))
        XDM_SETUNSUPPORTEDPARAM(error);

    if(native_error & (1U << IVD_FATALERROR))
        XDM_SETFATALERROR(error);

    if(native_error & (1U << IVD_INVALID_BITSTREAM))
        XDM_SETCORRUPTEDDATA(error);

    if(native_error & (1U << IVD_INCOMPLETE_BITSTREAM))
        XDM_SETINSUFFICIENTDATA(error);

    /*
     * Resolution changes are not currently supported by
     * the VPAD XDAIS wrapper.
     */
    if(detail == IVD_RES_CHANGED ||
       detail == IVD_STREAM_WIDTH_HEIGHT_NOT_SUPPORTED)
    {
        XDM_SETUNSUPPORTEDINPUT(error);
        XDM_SETFATALERROR(error);
    }

    if(detail == IVD_MEM_ALLOC_FAILED)
        XDM_SETFATALERROR(error);

    /*
     * Missing Annex B start code is a compressed
     * bitstream error, not an internal decoder failure.
     */
    if(detail == ERROR_START_CODE_NOT_FOUND)
        XDM_SETCORRUPTEDDATA(error);

    /*
     * Unknown failures must not be silently classified
     * as recoverable.
     */
    if(error == 0)
        XDM_SETFATALERROR(error);

    return error;
}

static XDAS_Int32 process(IVIDDEC2_Handle handle,
                          XDM1_BufDesc *inBufs,
                          XDM_BufDesc *outBufs,
                          IVIDDEC2_InArgs *inArgs,
                          IVIDDEC2_OutArgs *outArgs)
{
    LIBAVCDEC_VPAD_Obj *obj =
        (LIBAVCDEC_VPAD_Obj *)handle;
    XDAS_Int32 required_output_size;
    LIBAVCDEC_VPAD_IdMode requested_mode;
    ih264d_video_decode_ip_t ip;
    ih264d_video_decode_op_t op;
    ivd_video_decode_ip_t *native_in =
        &ip.s_ivd_video_decode_ip_t;
    ivd_video_decode_op_t *native_out =
        &op.s_ivd_video_decode_op_t;
    IV_API_CALL_STATUS_T result;


    /* Do not access an invalid output argument structure. */
    if(outArgs == NULL ||
       outArgs->size != sizeof(*outArgs))
        return IVIDDEC2_EFAIL;

    /* Initialize every output field and preserve the size. */
    memset(outArgs, 0, sizeof(*outArgs));
    outArgs->size = sizeof(*outArgs);
    outArgs->outBufsInUseFlag = XDAS_FALSE;

    if(obj == NULL ||
       obj->initialized != XDAS_TRUE ||
       obj->decoder.handle == NULL)
        goto invalid_arguments;

    if(inArgs == NULL ||
       inArgs->size != sizeof(*inArgs))
        goto invalid_arguments;

    if(inArgs->inputID <= 0 ||
       inArgs->numBytes < 0)
        goto invalid_arguments;

    if(inArgs->numBytes == 0)
    {
        /* Zero-byte calls are reserved for delayed frame draining. */
        if(obj->flushing != XDAS_TRUE)
            goto invalid_arguments;
    }
    else
    {
        /* RESET is required before accepting input after FLUSH. */
        if(obj->flushing == XDAS_TRUE)
            goto invalid_arguments;

        if(inBufs == NULL ||
           inBufs->numBufs != 1 ||
           inBufs->descs[0].buf == NULL ||
           inBufs->descs[0].bufSize <= 0 ||
           inArgs->numBytes > inBufs->descs[0].bufSize)
            goto invalid_arguments;
    }

    required_output_size = output_buffer_size(obj);

    if(outBufs == NULL ||
       outBufs->numBufs != 1 ||
       outBufs->bufs == NULL ||
       outBufs->bufSizes == NULL ||
       outBufs->bufs[0] == NULL ||
       outBufs->bufSizes[0] < required_output_size)
        goto invalid_arguments;

    /*
     * Select the picture ID protocol after validating all buffers.
     * Changing protocols requires a successful RESET.
     */
    if((UWORD32)inArgs->inputID & LIBAVCDEC_VPAD_PICTURE_ID_TAG)
    {
        if(((UWORD32)inArgs->inputID &
            LIBAVCDEC_VPAD_PICTURE_ID_MASK) == 0)
            goto invalid_arguments;

        requested_mode = LIBAVCDEC_VPAD_ID_TAGGED;
    }
    else
    {
        requested_mode = LIBAVCDEC_VPAD_ID_LEGACY;
    }

    if(obj->picture_id_mode != LIBAVCDEC_VPAD_ID_UNSET &&
       obj->picture_id_mode != requested_mode)
        goto invalid_arguments;

    obj->picture_id_mode = requested_mode;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));

    native_in->u4_size = sizeof(ip);
    native_in->e_cmd = IVD_CMD_VIDEO_DECODE;
    native_in->u4_ts = (UWORD32)inArgs->inputID;
    native_in->u4_num_Bytes = (UWORD32)inArgs->numBytes;

    if(inArgs->numBytes > 0)
    {
        native_in->pv_stream_buffer =
            inBufs->descs[0].buf;

        XDM_SETACCESSMODE_READ(
            inBufs->descs[0].accessMask);
    }

    native_in->s_out_buffer.u4_num_bufs = 1;
    native_in->s_out_buffer.pu1_bufs[0] =
        (UWORD8 *)outBufs->bufs[0];

    native_in->s_out_buffer.u4_min_out_buf_size[0] =
        (UWORD32)outBufs->bufSizes[0];

    native_out->u4_size = sizeof(op);

    result = ih264d_api_function(
        obj->decoder.handle, &ip, &op);

    obj->decoder.last_error = native_out->u4_error_code;

    /* The native decoder never retains caller output buffers. */
    outArgs->freeBufID[0] = inArgs->inputID;

    if(native_out->u4_num_bytes_consumed >
       (UWORD32)inArgs->numBytes)
    {
        XDM_SETFATALERROR(
            outArgs->decodedBufs.extendedError);

        goto decode_failed;
    }

    outArgs->bytesConsumed =
        (XDAS_Int32)native_out->u4_num_bytes_consumed;

    /*
     * Native FLUSH exhaustion is normal completion,
     * not a decoding failure.
     */
    if(obj->flushing == XDAS_TRUE &&
       result == IV_FAIL &&
       native_out->u4_error_code == 0 &&
       native_out->u4_output_present == 0 &&
       native_out->u4_frame_decoded_flag == 0 &&
       native_out->u4_num_bytes_consumed == 0)
    {
        outArgs->decodedBufs.frameType = IVIDEO_NA_FRAME;
        outArgs->decodedBufs.frameStatus =
            IVIDEO_FRAME_NOTAVAILABLE;

        goto decode_no_output;
    }

    /*
     * Preserve native error details and translate the
     * generic error categories into legacy XDM flags.
     * Do not expose output pictures from failed calls.
     */
    if(result != IV_SUCCESS ||
       native_out->u4_error_code != 0)
    {
        outArgs->decodedBufs.extendedError =
            translate_decode_error(native_out->u4_error_code);

        outArgs->decodedBufs.frameType = IVIDEO_NA_FRAME;
        outArgs->decodedBufs.frameStatus =
            IVIDEO_FRAME_NOTAVAILABLE;

        goto decode_failed;
    }

    if(native_out->u4_output_present)
    {
        iv_yuv_buf_t *frame =
            &native_out->s_disp_frm_buf;

        IVIDEO1_BufDesc *display =
            &outArgs->displayBufs[0];

        UWORD32 pitch;
        UWORD32 frame_size;

        /*
         * Validate the returned native frame before
         * exposing its descriptor to the application.
         */
        if(native_out->e_output_format != IV_YUV_422ILE ||
           frame->pv_y_buf != outBufs->bufs[0] ||
           frame->u4_y_wd == 0 ||
           frame->u4_y_ht == 0 ||
           frame->u4_y_wd > (UWORD32)obj->params.maxWidth ||
           frame->u4_y_ht > (UWORD32)obj->params.maxHeight ||
           frame->u4_y_strd != output_stride_pixels(obj) ||
           (frame->u4_y_wd & 1U) ||
           (frame->u4_y_ht & 1U) ||
           !native_out->u4_progressive_frame_flag)
        {
            XDM_SETFATALERROR(
                outArgs->decodedBufs.extendedError);

            goto decode_failed;
        }

        pitch = frame->u4_y_strd * 2U;
        frame_size = pitch * frame->u4_y_ht;

        if(frame_size > (UWORD32)outBufs->bufSizes[0])
        {
            XDM_SETFATALERROR(
                outArgs->decodedBufs.extendedError);

            goto decode_failed;
        }

        display->numBufs = 1;
        display->frameWidth = (XDAS_Int32)frame->u4_y_wd;
        display->frameHeight = (XDAS_Int32)frame->u4_y_ht;
        display->framePitch = (XDAS_Int32)pitch;

        display->bufDesc[0].buf = outBufs->bufs[0];
        display->bufDesc[0].bufSize = (XDAS_Int32)frame_size;

        XDM_SETACCESSMODE_WRITE(
            display->bufDesc[0].accessMask);

        display->frameType = IVIDEO_NA_FRAME;
        display->frameStatus = IVIDEO_FRAME_NOERROR;
        display->contentType = IVIDEO_PROGRESSIVE;
        display->chromaFormat = XDM_YUV_422ILE;

        /*
         * Tagged mode returns the original logical picture ID.
         * Legacy mode identifies the current physical output buffer.
         * Pixels always reside in the current caller-owned buffer.
         */
        if(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_TAGGED)
            outArgs->outputID[0] = (XDAS_Int32)native_out->u4_ts;
        else
            outArgs->outputID[0] = inArgs->inputID;
    }

    /*
     * Native reference pictures remain internal.
     * No separate caller-owned decoded picture is available.
     */
    outArgs->decodedBufs.frameType = IVIDEO_NA_FRAME;

    /*
     * Tagged protocol reports whether a new picture was decoded.
     * Reference pixels remain internal and numBufs remains zero.
     */
    if(obj->picture_id_mode == LIBAVCDEC_VPAD_ID_TAGGED &&
       native_out->u4_frame_decoded_flag)
        outArgs->decodedBufs.frameStatus = IVIDEO_FRAME_NOERROR;
    else
        outArgs->decodedBufs.frameStatus = IVIDEO_FRAME_NOTAVAILABLE;

    if(outArgs->outputID[0] != 0)
        return IVIDDEC2_EOK;

decode_no_output:

    cleanup_output_cache(outBufs->bufs[0],
                         outBufs->bufSizes[0]);

    return IVIDDEC2_EOK;

decode_failed:

    cleanup_output_cache(outBufs->bufs[0],
                         outBufs->bufSizes[0]);

    return IVIDDEC2_EFAIL;

invalid_arguments:

    XDM_SETUNSUPPORTEDPARAM(outArgs->decodedBufs.extendedError);
    XDM_SETFATALERROR(outArgs->decodedBufs.extendedError);

    return IVIDDEC2_EFAIL;
}

static void get_buffer_requirements(
    const LIBAVCDEC_VPAD_Obj *obj,
    XDM_AlgBufInfo *info)
{
    XDAS_Int32 pixels;
    XDAS_Int32 input_size;

    pixels = obj->params.maxWidth * obj->params.maxHeight;
    input_size = pixels * 3 / 2;

    if(input_size < 256000)
        input_size = 256000;

    memset(info, 0, sizeof(*info));

    info->minNumInBufs = 1;
    info->minNumOutBufs = 1;
    info->minInBufSize[0] = input_size;
    info->minOutBufSize[0] = output_buffer_size(obj);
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
        case XDM_GETBUFINFO:
        {
            ih264d_ctl_getbufinfo_op_t info;

            if(vpad_libavc_get_buf_info(&obj->decoder, &info) != 0)
            {
                XDM_SETFATALERROR(status->extendedError);
                return XDM_EFAIL;
            }

            status->maxNumDisplayBufs = 1;
            get_buffer_requirements(obj, &status->bufInfo);

            return XDM_EOK;
        }

        case XDM_GETSTATUS:
        {
            ih264d_ctl_getstatus_op_t native_status;
            ivd_ctl_getstatus_op_t *native;

            if(vpad_libavc_get_status(&obj->decoder,
                                      &native_status) != 0)
            {
                XDM_SETFATALERROR(status->extendedError);
                return XDM_EFAIL;
            }

            native = &native_status.s_ivd_ctl_getstatus_op_t;

            status->maxNumDisplayBufs = 1;
            status->outputWidth = native->u4_pic_wd;
            status->outputHeight = native->u4_pic_ht;
            status->frameRate = 0;
            status->bitRate = 0;
            status->outputChromaFormat = XDM_YUV_422ILE;

            switch(native->e_content_type)
            {
                case IV_INTERLACED:
                case IV_INTERLACED_FRAME:
                    status->contentType = IVIDEO_INTERLACED;
                    break;

                case IV_INTERLACED_TOPFIELD:
                    status->contentType = IVIDEO_INTERLACED_TOPFIELD;
                    break;

                case IV_INTERLACED_BOTTOMFIELD:
                    status->contentType = IVIDEO_INTERLACED_BOTTOMFIELD;
                    break;

                default:
                    status->contentType = IVIDEO_PROGRESSIVE;
                    break;
            }

            get_buffer_requirements(obj, &status->bufInfo);

            return XDM_EOK;
        }

        case XDM_GETVERSION:
        if(status->data.buf == NULL ||
           status->data.bufSize <=
               (XDAS_Int32)(sizeof(LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY) - 1))
        {
            XDM_SETUNSUPPORTEDPARAM(status->extendedError);
            return XDM_EFAIL;
        }

        if(vpad_libavc_get_version(
               &obj->decoder,
               (char *)status->data.buf,
               (size_t)status->data.bufSize -
               (sizeof(LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY) - 1)) != 0)
        {
            XDM_SETUNSUPPORTEDPARAM(status->extendedError);
            return XDM_EFAIL;
        }

        strcat((char *)status->data.buf,
               LIBAVCDEC_VPAD_PICTURE_ID_CAPABILITY);

        XDM_SETACCESSMODE_WRITE(status->data.accessMask);
        return XDM_EOK;

    case XDM_RESET:
        if(vpad_libavc_reset(&obj->decoder) != 0 ||
           vpad_libavc_configure(&obj->decoder,
                                IVD_DECODE_FRAME,
                                output_stride_pixels(obj),
                                IVD_DISPLAY_FRAME_OUT) != 0)
        {
            XDM_SETFATALERROR(status->extendedError);
            return XDM_EFAIL;
        }

        obj->flushing = XDAS_FALSE;
        obj->picture_id_mode = LIBAVCDEC_VPAD_ID_UNSET;
        return XDM_EOK;

    case XDM_FLUSH:
        if(obj->flushing)
            return XDM_EOK;

        if(vpad_libavc_flush(&obj->decoder) != 0)
        {
            XDM_SETFATALERROR(status->extendedError);
            return XDM_EFAIL;
        }

        obj->flushing = XDAS_TRUE;
        return XDM_EOK;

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
                             output_stride_pixels(obj),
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
