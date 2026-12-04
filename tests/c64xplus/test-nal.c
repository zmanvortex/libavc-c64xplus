#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "ih264d_bitstrm.h"

extern WORD32 ih264d_process_nal_unit(
    dec_bit_stream_t *ps_bitstrm,
    UWORD8 *pu1_nal_unit,
    UWORD32 u4_numbytes_in_nal_unit);

static void test_nal(const UWORD8 *input,
                     UWORD32 length,
                     UWORD32 expected_word,
                     UWORD32 expected_rbsp)
{
    UWORD32 buffer[32];
    dec_bit_stream_t bs;
    WORD32 result;

    memset(buffer, 0xa5, sizeof(buffer));
    memset(&bs, 0, sizeof(bs));

    memcpy(buffer, input, length);

    result = ih264d_process_nal_unit(
        &bs, (UWORD8 *)buffer, length);

    assert(result == (WORD32)expected_rbsp);
    assert(bs.pu4_buffer == buffer);
    assert(bs.u4_ofst == 0);
    assert(bs.u4_max_ofst == (expected_rbsp + 1) * 8
           || (length == 0 && bs.u4_max_ofst == 0));
    assert(buffer[0] == expected_word);

    if(length < 3)
        assert(buffer[1] == 0);

    assert(buffer[2] == 0xa5a5a5a5U);

    printf("PASS: NAL length %u, RBSP %u, word %08x\n",
           length, expected_rbsp, buffer[0]);
}

int main(void)
{
    static const UWORD8 empty[] = {0};
    static const UWORD8 eos[] = {0x0b};
    static const UWORD8 aud[] = {0x09, 0xf0};
    static const UWORD8 three[] = {0x67, 0x42, 0x80};
    static const UWORD8 four[] = {0x67, 0x42, 0x12, 0x80};
    static const UWORD8 escaped[] = {0x06, 0x00, 0x00, 0x03, 0x01};

    test_nal(empty,   0, 0x00000000U, 0);
    test_nal(eos,     1, 0x0b000000U, 0);
    test_nal(aud,     2, 0x09f00000U, 1);
    test_nal(three,   3, 0x67428000U, 2);
    test_nal(four,    4, 0x67421280U, 3);
    test_nal(escaped, 5, 0x06000001U, 3);

    puts("PASS: all NAL conversion tests");
    return 0;
}
