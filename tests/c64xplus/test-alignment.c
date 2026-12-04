/*
 * Compile-time verification of decoder memory alignment
 * requirements for the C64x+ COFF ABI.
 */

#include <stddef.h>
#include "ih264_defs.h"
#include "ih264d_bitstrm.h"
#include "ih264d_defs.h"
#include "ih264d_debug.h"
#include "ih264d_tables.h"
#include "ih264d_structs.h"
#include "ih264d_cabac.h"

#define CHECK(name, condition)     typedef char check_##name[(condition) ? 1 : -1]

#define ALIGNED_MEMBER(type, member, alignment)     ((offsetof(type, member) % (alignment)) == 0)

/* Fundamental ABI requirements. */
CHECK(pointer_size, sizeof(void *) == 4);
CHECK(word8_size, sizeof(WORD8) == 1);
CHECK(word16_size, sizeof(WORD16) == 2);
CHECK(word32_size, sizeof(WORD32) == 4);

/* Macroblock neighbor arrays. */
CHECK(neighbor_stride,
      sizeof(mb_neigbour_params_t) % 4 == 0);
CHECK(neighbor_pred_modes,
      ALIGNED_MEMBER(mb_neigbour_params_t, pi1_intrapredmodes, 4));
CHECK(neighbor_nnz_y,
      ALIGNED_MEMBER(mb_neigbour_params_t, pu1_nnz_y, 4));
CHECK(neighbor_nnz_uv,
      ALIGNED_MEMBER(mb_neigbour_params_t, pu1_nnz_uv, 4));

/* Decoder context arrays accessed as 32-bit words. */
CHECK(left_pred_modes,
      ALIGNED_MEMBER(dec_struct_t, pi1_left_pred_mode, 4));
CHECK(left_nnz_y,
      ALIGNED_MEMBER(dec_struct_t, pu1_left_nnz_y, 4));
CHECK(left_nnz_uv,
      ALIGNED_MEMBER(dec_struct_t, pu1_left_nnz_uv, 4));
CHECK(left_mv_context,
      ALIGNED_MEMBER(dec_struct_t, u1_left_mv_ctxt_inc_arr, 4));
CHECK(left_ref_context,
      ALIGNED_MEMBER(dec_struct_t, i1_left_ref_idx_ctx_inc_arr, 4));

/* Parsed macroblock reference index arrays. */
CHECK(parse_mb_stride,
      sizeof(parse_pmbarams_t) % 4 == 0);
CHECK(parse_mb_ref_idx,
      ALIGNED_MEMBER(parse_pmbarams_t, i1_ref_idx, 4));
CHECK(parse_mb_ref_idx_row,
      sizeof(((parse_pmbarams_t *)0)->i1_ref_idx[0]) == 4);

/* CABAC context uses byte accesses and needs no extra padding. */
CHECK(cabac_context_size,
      sizeof(ctxt_inc_mb_info_t) == 25);

/* Expected structure layouts for this ABI. */
CHECK(neighbor_size, sizeof(mb_neigbour_params_t) == 36);
CHECK(parse_mb_size, sizeof(parse_pmbarams_t) == 36);
CHECK(parse_mb_ref_offset,
      offsetof(parse_pmbarams_t, i1_ref_idx) == 24);
