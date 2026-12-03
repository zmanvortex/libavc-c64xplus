
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>

typedef uint8_t UWORD8;
typedef uint32_t UWORD32;

typedef struct {
    UWORD32 u4_y_wd, u4_y_strd, u4_u_strd;
    void *pv_y_buf;
} Frame;

typedef struct {
    Frame s_disp_frm_buf;
} Display;

static void convert(Frame *ps_op_frm, Display *pv_disp_op,
                    UWORD8 *pu1_y_src, UWORD8 *pu1_uv_src,
                    UWORD32 u4_start_y, UWORD32 u4_num_rows_y)
{

    {
        UWORD8 *pu1_dst;
        UWORD32 row, col;
        UWORD32 width = pv_disp_op->s_disp_frm_buf.u4_y_wd;
        UWORD32 dst_stride = pv_disp_op->s_disp_frm_buf.u4_y_strd * 2;

        pu1_dst = (UWORD8 *)pv_disp_op->s_disp_frm_buf.pv_y_buf;
        pu1_dst += u4_start_y * dst_stride;

        /* Convert NV12 to packed UYVY using vertical chroma replication. */
        for(row = 0; row < u4_num_rows_y; row++)
        {
            const UWORD8 *y = pu1_y_src + row * ps_op_frm->u4_y_strd;
            const UWORD8 *uv = pu1_uv_src + (row >> 1) * ps_op_frm->u4_u_strd;
            UWORD8 *dst = pu1_dst + row * dst_stride;

            for(col = 0; col + 1 < width; col += 2)
            {
                dst[2 * col]     = uv[col];
                dst[2 * col + 1] = y[col];
                dst[2 * col + 2] = uv[col + 1];
                dst[2 * col + 3] = y[col + 1];
            }
        }
    }

}

int main(void)
{
    UWORD8 y[24] = {
        10,20,30,40,0,0,
        50,60,70,80,0,0,
        90,100,110,120,0,0,
        130,140,150,160,0,0
    };
    UWORD8 uv[12] = {
        101,151,102,152,0,0,
        103,153,104,154,0,0
    };
    UWORD8 dst[48];
    UWORD8 expected[48] = {
        101,10,151,20,102,30,152,40,255,255,255,255,
        101,50,151,60,102,70,152,80,255,255,255,255,
        103,90,153,100,104,110,154,120,255,255,255,255,
        103,130,153,140,104,150,154,160,255,255,255,255
    };

    Frame src = {4,6,6,y};
    Display out = {{4,6,0,dst}};

    memset(dst,255,sizeof(dst));
    convert(&src,&out,y,uv,0,4);
    assert(memcmp(dst,expected,sizeof(dst)) == 0);
    puts("PASS: UYVY byte order, chroma replication and padded strides");

    memset(dst,255,sizeof(dst));
    convert(&src,&out,y,uv,0,2);
    convert(&src,&out,y+12,uv+6,2,2);
    assert(memcmp(dst,expected,sizeof(dst)) == 0);
    puts("PASS: partial-row conversion");

    return 0;
}
