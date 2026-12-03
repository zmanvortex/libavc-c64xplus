#include "ih264_typedefs.h"
#include "ih264_macros.h"
#include "ih264_platform_macros.h"
#include "ih264d_tables.h"
#include "iv.h"
#include "ivd.h"
#include "ih264d.h"
#include "ih264d_defs.h"
#include <string.h>
#include <limits.h>
#include <stddef.h>
#include "ih264d_inter_pred.h"
#include "ih264d_structs.h"
#include "ih264d_nal.h"
#include "ih264d_error_handler.h"
#include "ih264d_defs.h"
#include "ithread.h"
#include "ih264d_parse_slice.h"
#include "ih264d_function_selector.h"
#include "ih264_error.h"
#include "ih264_disp_mgr.h"
#include "ih264_buf_mgr.h"
#include "ih264d_deblocking.h"
#include "ih264d_parse_cavlc.h"
#include "ih264d_parse_cabac.h"
#include "ih264d_utils.h"
#include "ih264d_format_conv.h"
#include "ih264d_parse_headers.h"
#include "ih264d_thread_compute_bs.h"
#include <assert.h>

const UWORD32 mem_size_00 = sizeof(void *);
const UWORD32 mem_size_01 = sizeof(iv_obj_t);
const UWORD32 mem_size_02 = sizeof(dec_struct_t);
const UWORD32 mem_size_03 = sizeof(dec_seq_params_t);
const UWORD32 mem_size_04 = sizeof(dec_pic_params_t);
const UWORD32 mem_size_05 = sizeof(dpb_manager_t);
const UWORD32 mem_size_06 = sizeof(pred_info_t);
const UWORD32 mem_size_07 = sizeof(disp_mgr_t);
const UWORD32 mem_size_08 = sizeof(buf_mgr_t);
const UWORD32 mem_size_09 = sizeof(struct pic_buffer_t);
const UWORD32 mem_size_10 = sizeof(dec_err_status_t);
const UWORD32 mem_size_11 = sizeof(sei);
const UWORD32 mem_size_12 = sizeof(dpb_commands_t);
const UWORD32 mem_size_13 = sizeof(dec_bit_stream_t);
const UWORD32 mem_size_14 = sizeof(dec_slice_params_t);
const UWORD32 mem_size_15 = sizeof(bin_ctxt_model_t);
const UWORD32 mem_size_16 = sizeof(ctxt_inc_mb_info_t);
const UWORD32 mem_size_17 = sizeof(neighbouradd_t);
const UWORD32 mem_size_18 = sizeof(col_mv_buf_t);
const UWORD32 mem_size_19 = sizeof(parse_pmbarams_t);
const UWORD32 mem_size_20 = sizeof(parse_part_params_t);
const UWORD32 mem_size_21 = sizeof(deblkmb_neighbour_t);
const UWORD32 mem_size_22 = sizeof(mv_pred_t);
const UWORD32 mem_size_23 = sizeof(mb_neigbour_params_t);
const UWORD32 mem_size_24 = sizeof(deblk_mb_t);
const UWORD32 mem_size_25 = sizeof(dec_mb_info_t);
const UWORD32 mem_size_26 = sizeof(dec_slice_struct_t);
const UWORD32 mem_size_27 = sizeof(pred_info_pkd_t);
const UWORD32 mem_size_28 = sizeof(tu_sblk4x4_coeff_data_t);
const UWORD32 mem_size_29 = sizeof(tu_blk8x8_coeff_data_t);
const UWORD32 mem_const_00 = MAX_NUM_SEQ_PARAMS;
const UWORD32 mem_const_01 = MAX_NUM_PIC_PARAMS;
const UWORD32 mem_const_02 = TOTAL_LIST_ENTRIES;
const UWORD32 mem_const_03 = PAD_MAP_IDX_POC;
const UWORD32 mem_const_04 = NUM_CABAC_CTXTS;
const UWORD32 mem_const_05 = MAX_REF_BUF_SIZE;
const UWORD32 mem_const_06 = PRED_BUFFER_WIDTH;
const UWORD32 mem_const_07 = PRED_BUFFER_HEIGHT;
const UWORD32 mem_const_08 = MB_LUM_SIZE;
const UWORD32 mem_const_09 = MAX_REF_BUFS;
const UWORD32 mem_const_10 = MAX_FRAMES;
const UWORD32 mem_const_11 = H264_MAX_REF_PICS;
const UWORD32 mem_const_12 = MV_SCRATCH_BUFS;
const UWORD32 mem_const_13 = PAD_MV_BANK_ROW;
const UWORD32 mem_const_14 = MB_SIZE;
const UWORD32 mem_const_15 = MAX_DISP_BUFS_NEW;
