#include "vpad_libavc.h"
#include "ih264d_structs.h"
#include <string.h>

static int pool_is_empty(const VpadMemPool *pool)
{
    return vpad_pool_validate(pool) == 0 &&
           pool->active_allocations == 0 &&
           pool->used == 0 &&
           pool->invalid_frees == 0 &&
           vpad_pool_available(pool) ==
               pool->capacity - VPAD_POOL_ALIGNMENT;
}

int vpad_libavc_get_status(
    VpadLibavc *decoder,
    ih264d_ctl_getstatus_op_t *status)
{
    ih264d_ctl_getstatus_ip_t ip;

    if(decoder == NULL || decoder->handle == NULL || status == NULL)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(status, 0, sizeof(*status));

    ip.s_ivd_ctl_getstatus_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_ctl_getstatus_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_getstatus_ip_t.e_sub_cmd = IVD_CMD_CTL_GETPARAMS;

    status->s_ivd_ctl_getstatus_op_t.u4_size = sizeof(*status);

    if(ih264d_api_function(decoder->handle, &ip, status) != IV_SUCCESS)
    {
        decoder->last_error =
            status->s_ivd_ctl_getstatus_op_t.u4_error_code;
        return -1;
    }

    decoder->last_error = 0;
    return 0;
}

int vpad_libavc_get_buf_info(
    VpadLibavc *decoder,
    ih264d_ctl_getbufinfo_op_t *info)
{
    ih264d_ctl_getbufinfo_ip_t ip;

    if(decoder == NULL || decoder->handle == NULL || info == NULL)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(info, 0, sizeof(*info));

    ip.s_ivd_ctl_getbufinfo_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_ctl_getbufinfo_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_getbufinfo_ip_t.e_sub_cmd = IVD_CMD_CTL_GETBUFINFO;

    info->s_ivd_ctl_getbufinfo_op_t.u4_size = sizeof(*info);

    if(ih264d_api_function(decoder->handle, &ip, info) != IV_SUCCESS)
    {
        decoder->last_error =
            info->s_ivd_ctl_getbufinfo_op_t.u4_error_code;
        return -1;
    }

    decoder->last_error = 0;
    return 0;
}

int vpad_libavc_reset(VpadLibavc *decoder)
{
    ih264d_ctl_reset_ip_t ip;
    ih264d_ctl_reset_op_t op;
    IV_API_CALL_STATUS_T result;

    if(decoder == NULL || decoder->handle == NULL)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));

    ip.s_ivd_ctl_reset_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_ctl_reset_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_reset_ip_t.e_sub_cmd = IVD_CMD_CTL_RESET;

    op.s_ivd_ctl_reset_op_t.u4_size = sizeof(op);

    result = ih264d_api_function(decoder->handle, &ip, &op);

    decoder->last_error = op.s_ivd_ctl_reset_op_t.u4_error_code;

    if(result != IV_SUCCESS || decoder->last_error != 0)
        return -1;

    return vpad_libavc_configure(decoder,
                                 IVD_DECODE_FRAME,
                                 0,
                                 IVD_DISPLAY_FRAME_OUT);
}

int vpad_libavc_flush(VpadLibavc *decoder)
{
    ih264d_ctl_flush_ip_t ip;
    ih264d_ctl_flush_op_t op;
    IV_API_CALL_STATUS_T result;

    if(decoder == NULL || decoder->handle == NULL)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));

    ip.s_ivd_ctl_flush_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_ctl_flush_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_flush_ip_t.e_sub_cmd = IVD_CMD_CTL_FLUSH;

    op.s_ivd_ctl_flush_op_t.u4_size = sizeof(op);

    result = ih264d_api_function(decoder->handle, &ip, &op);

    decoder->last_error = op.s_ivd_ctl_flush_op_t.u4_error_code;

    if(result != IV_SUCCESS || decoder->last_error != 0)
        return -1;

    return 0;
}

int vpad_libavc_set_limits(VpadLibavc *decoder,
                          UWORD32 max_width,
                          UWORD32 max_height)
{
    dec_struct_t *ps_dec;

    if(decoder == NULL || decoder->handle == NULL ||
       decoder->handle->pv_codec_handle == NULL)
        return -1;

    if(max_width == 0 || max_height == 0 ||
       max_width > 720 || max_height > 480 ||
       (max_width & 1U) || (max_height & 1U))
        return -1;

    ps_dec = (dec_struct_t *)decoder->handle->pv_codec_handle;

    if(ps_dec->i4_header_decoded != 0 ||
       ps_dec->pu1_bits_buf_dynamic != NULL)
        return -1;

    ps_dec->u2_vpad_max_width = (UWORD16)max_width;
    ps_dec->u2_vpad_max_height = (UWORD16)max_height;

    decoder->last_error = 0;

    return 0;
}

int vpad_libavc_get_version(VpadLibavc *decoder,
                           char *buffer,
                           size_t buffer_size)
{
    ih264d_ctl_getversioninfo_ip_t ip;
    ih264d_ctl_getversioninfo_op_t op;
    IV_API_CALL_STATUS_T result;

    if(decoder == NULL || decoder->handle == NULL ||
       buffer == NULL || buffer_size == 0 ||
       buffer_size > 0x7fffffffU)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));

    ip.s_ivd_ctl_getversioninfo_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_ctl_getversioninfo_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_getversioninfo_ip_t.e_sub_cmd = IVD_CMD_CTL_GETVERSION;
    ip.s_ivd_ctl_getversioninfo_ip_t.pv_version_buffer = buffer;
    ip.s_ivd_ctl_getversioninfo_ip_t.u4_version_buffer_size =
        (UWORD32)buffer_size;

    op.s_ivd_ctl_getversioninfo_op_t.u4_size = sizeof(op);

    result = ih264d_api_function(decoder->handle, &ip, &op);

    decoder->last_error =
        op.s_ivd_ctl_getversioninfo_op_t.u4_error_code;

    if(result != IV_SUCCESS || decoder->last_error != 0)
        return -1;

    return 0;
}

int vpad_libavc_destroy(VpadLibavc *decoder)
{
    ih264d_delete_ip_t ip;
    ih264d_delete_op_t op;

    if(decoder == NULL)
        return -1;

    if(decoder->handle != NULL)
    {
        memset(&ip, 0, sizeof(ip));
        memset(&op, 0, sizeof(op));

        ip.s_ivd_delete_ip_t.u4_size = sizeof(ip);
        ip.s_ivd_delete_ip_t.e_cmd = IVD_CMD_DELETE;
        op.s_ivd_delete_op_t.u4_size = sizeof(op);

        if(ih264d_api_function(decoder->handle, &ip, &op)
           != IV_SUCCESS)
        {
            decoder->last_error =
                op.s_ivd_delete_op_t.u4_error_code;
            return -1;
        }

        decoder->handle = NULL;
    }

    if(!pool_is_empty(&decoder->pool))
        return -2;

    decoder->last_error = 0;

    return 0;
}

int vpad_libavc_configure(VpadLibavc *decoder,
                         IVD_VIDEO_DECODE_MODE_T decode_mode,
                         UWORD32 display_width,
                         IVD_DISPLAY_FRAME_OUT_MODE_T output_mode)
{
    ih264d_ctl_set_config_ip_t config_ip;
    ih264d_ctl_set_config_op_t config_op;

    if(decoder == NULL || decoder->handle == NULL)
        return -1;

    memset(&config_ip, 0, sizeof(config_ip));
    memset(&config_op, 0, sizeof(config_op));

    config_ip.s_ivd_ctl_set_config_ip_t.u4_size =
        sizeof(config_ip);
    config_ip.s_ivd_ctl_set_config_ip_t.e_cmd =
        IVD_CMD_VIDEO_CTL;
    config_ip.s_ivd_ctl_set_config_ip_t.e_sub_cmd =
        IVD_CMD_CTL_SETPARAMS;
    config_ip.s_ivd_ctl_set_config_ip_t.e_vid_dec_mode =
        decode_mode;
    config_ip.s_ivd_ctl_set_config_ip_t.u4_disp_wd =
        display_width;
    config_ip.s_ivd_ctl_set_config_ip_t.e_frm_skip_mode =
        IVD_SKIP_NONE;
    config_ip.s_ivd_ctl_set_config_ip_t.e_frm_out_mode =
        output_mode;

    config_op.s_ivd_ctl_set_config_op_t.u4_size =
        sizeof(config_op);

    if(ih264d_api_function(decoder->handle,
                          &config_ip, &config_op) != IV_SUCCESS)
    {
        decoder->last_error =
            config_op.s_ivd_ctl_set_config_op_t.u4_error_code;
        return -1;
    }

    decoder->last_error = 0;

    return 0;
}

int vpad_libavc_create(VpadLibavc *decoder,
                       void *memory,
                       size_t memory_size)
{
    ih264d_create_ip_t ip;
    ih264d_create_op_t op;

    ih264d_ctl_set_num_cores_ip_t cores_ip;
    ih264d_ctl_set_num_cores_op_t cores_op;

    UWORD32 saved_error;
    int cleanup_result;

    if(decoder == NULL)
        return -1;

    memset(decoder, 0, sizeof(*decoder));

    if(vpad_pool_init(&decoder->pool, memory, memory_size) != 0)
        return -1;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));

    ip.s_ivd_create_ip_t.u4_size = sizeof(ip);
    ip.s_ivd_create_ip_t.e_cmd = IVD_CMD_CREATE;
    ip.s_ivd_create_ip_t.e_output_format = IV_YUV_422ILE;
    ip.s_ivd_create_ip_t.u4_share_disp_buf = 0;
    ip.s_ivd_create_ip_t.pf_aligned_alloc = vpad_pool_alloc;
    ip.s_ivd_create_ip_t.pf_aligned_free = vpad_pool_free;
    ip.s_ivd_create_ip_t.pv_mem_ctxt = &decoder->pool;

    ip.u4_enable_frame_info = 0;
    ip.u4_keep_threads_active = 0;
    ip.u4_disable_ref_retention = 0;

    op.s_ivd_create_op_t.u4_size = sizeof(op);

    if(ih264d_api_function(NULL, &ip, &op) != IV_SUCCESS)
    {
        decoder->last_error =
            op.s_ivd_create_op_t.u4_error_code;

        return pool_is_empty(&decoder->pool) ? -1 : -2;
    }

    decoder->handle = (iv_obj_t *)
        op.s_ivd_create_op_t.pv_handle;

    if(decoder->handle == NULL)
        return -2;

    decoder->handle->u4_size = sizeof(iv_obj_t);
    decoder->handle->pv_fxns = ih264d_api_function;

    /* Explicitly configure single-core decoding. */

    memset(&cores_ip, 0, sizeof(cores_ip));
    memset(&cores_op, 0, sizeof(cores_op));

    cores_ip.u4_size = sizeof(cores_ip);
    cores_ip.e_cmd = IVD_CMD_VIDEO_CTL;
    cores_ip.e_sub_cmd =
        (IVD_CONTROL_API_COMMAND_TYPE_T)
        IH264D_CMD_CTL_SET_NUM_CORES;
    cores_ip.u4_num_cores = 1;

    cores_op.u4_size = sizeof(cores_op);

    if(ih264d_api_function(decoder->handle,
                          &cores_ip, &cores_op) != IV_SUCCESS)
    {
        decoder->last_error = cores_op.u4_error_code;
        goto fail;
    }

    /* Decode complete frames and preserve display order. */

    if(vpad_libavc_configure(decoder,
                            IVD_DECODE_FRAME,
                            0,
                            IVD_DISPLAY_FRAME_OUT) != 0)
        goto fail;

    decoder->last_error = 0;

    return 0;

fail:
    saved_error = decoder->last_error;
    cleanup_result = vpad_libavc_destroy(decoder);
    decoder->last_error = saved_error;

    return cleanup_result == 0 ? -1 : -2;
}
