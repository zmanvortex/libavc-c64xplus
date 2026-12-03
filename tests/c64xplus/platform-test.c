#include "ih264_typedefs.h"
#include "ih264_platform_macros.h"

UWORD32 test_clz(UWORD32 x)
{
    return CLZ(x);
}

UWORD32 test_ctz(UWORD32 x)
{
    return CTZ(x);
}

UWORD32 test_swap(UWORD32 x)
{
    return ITT_BIG_ENDIAN(x);
}

void test_nop(void)
{
    NOP(4);
    DATA_SYNC();
}
