#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vpad_libavc.h"

#define POOL_SIZE (20U * 1024U * 1024U)
#define OUTPUT_SIZE (720U * 480U * 2U)
#define GUARD_SIZE 128

static unsigned char memory[POOL_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static unsigned char output[OUTPUT_SIZE + GUARD_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;

static size_t find_aud(const unsigned char *data,
                       size_t size, size_t start)
{
    size_t i;
    size_t prefix;

    for(i = start; i + 3 < size; i++)
    {
        prefix = 0;

        if(data[i] == 0 && data[i + 1] == 0)
        {
            if(data[i + 2] == 1)
                prefix = 3;
            else if(i + 4 < size &&
                    data[i + 2] == 0 && data[i + 3] == 1)
                prefix = 4;
        }

        if(prefix && (data[i + prefix] & 0x1f) == 9)
            return i;
    }

    return size;
}


static void check_guard(size_t capacity)
{
    size_t i;

    for(i = capacity; i < sizeof(output); i++)
        assert(output[i] == 0xa5);
}

static void run_case(const char *path,
                     unsigned int width,
                     unsigned int height,
                     int accept)
{
    FILE *file;
    unsigned char *data;
    long length;
    size_t size, pos, end;
    size_t capacity = width * height * 2U;
    size_t static_used;
    size_t static_allocations;
    unsigned int decoded = 0;
    unsigned int displayed = 0;
    unsigned int timestamp = 0;
    unsigned int calls;
    int rejected = 0;

    ih264d_video_decode_ip_t ip;
    ih264d_video_decode_op_t op;
    ivd_video_decode_ip_t *in = &ip.s_ivd_video_decode_ip_t;
    ivd_video_decode_op_t *res = &op.s_ivd_video_decode_op_t;
    IV_API_CALL_STATUS_T result;

    file = fopen(path, "rb");
    assert(file != NULL);
    assert(fseek(file, 0, SEEK_END) == 0);

    length = ftell(file);
    assert(length > 0);
    assert(length < 16 * 1024 * 1024);

    size = (size_t)length;
    rewind(file);

    data = calloc(1, size + 128);
    assert(data != NULL);
    assert(fread(data, 1, size, file) == size);
    fclose(file);

    assert(vpad_libavc_create(
        &decoder, memory, sizeof(memory)) == 0);

    assert(vpad_libavc_set_limits(
        &decoder, width, height) == 0);

    static_used = decoder.pool.used;
    static_allocations = decoder.pool.total_allocations;

    /* Verify that RESET preserves the configured limits. */
    assert(vpad_libavc_reset(&decoder) == 0);
    assert(decoder.pool.used == static_used);

    printf("Testing %s with limit %ux%u\n",
           path, width, height);

    assert(find_aud(data, size, 0) == 0);

    pos = 0;

    while(pos < size && !rejected)
    {
        end = find_aud(data, size, pos + 4);
        timestamp++;

        while(pos < end)
        {
            memset(&ip, 0, sizeof(ip));
            memset(&op, 0, sizeof(op));
            memset(output, 0xa5, sizeof(output));

            in->u4_size = sizeof(ip);
            in->e_cmd = IVD_CMD_VIDEO_DECODE;
            in->u4_ts = timestamp;
            in->u4_num_Bytes = end - pos;
            in->pv_stream_buffer = data + pos;

            in->s_out_buffer.u4_num_bufs = 1;
            in->s_out_buffer.pu1_bufs[0] = output;
            in->s_out_buffer.u4_min_out_buf_size[0] =
                capacity;

            res->u4_size = sizeof(op);

            result = ih264d_api_function(
                decoder.handle, &ip, &op);

            check_guard(capacity);
            assert(vpad_pool_validate(&decoder.pool) == 0);

            if(result != IV_SUCCESS || res->u4_error_code != 0)
            {
                printf("Native rejection: status=%d error=0x%08x\n",
                       result, res->u4_error_code);

                assert(!accept);

                assert(result == IV_FAIL);

                if(strstr(path, "interlaced") != NULL)
                    assert(res->u4_error_code == 0x00004059U);
                else
                    assert(res->u4_error_code == 0x00004011U);

                assert(res->u4_frame_decoded_flag == 0);
                assert(res->u4_output_present == 0);

                rejected = 1;
                break;
            }

            assert(res->u4_num_bytes_consumed > 0);
            assert(res->u4_num_bytes_consumed <= end - pos);

            pos += res->u4_num_bytes_consumed;

            if(res->u4_frame_decoded_flag)
                decoded++;

            if(res->u4_output_present)
            {
                assert(res->e_output_format == IV_YUV_422ILE);
                assert(res->s_disp_frm_buf.pv_y_buf == output);
                assert(res->s_disp_frm_buf.u4_y_wd == width);
                assert(res->s_disp_frm_buf.u4_y_ht == height);
                assert(res->s_disp_frm_buf.u4_y_strd == width);
                displayed++;
            }
        }
    }

    if(accept)
    {
        assert(!rejected);
        assert(decoded == 15);

        assert(vpad_libavc_set_limits(
            &decoder, width, height) == -1);

        assert(vpad_libavc_flush(&decoder) == 0);

        for(calls = 0; calls < 64; calls++)
        {
            memset(&ip, 0, sizeof(ip));
            memset(&op, 0, sizeof(op));
            memset(output, 0xa5, sizeof(output));

            in->u4_size = sizeof(ip);
            in->e_cmd = IVD_CMD_VIDEO_DECODE;
            in->s_out_buffer.u4_num_bufs = 1;
            in->s_out_buffer.pu1_bufs[0] = output;
            in->s_out_buffer.u4_min_out_buf_size[0] =
                capacity;

            res->u4_size = sizeof(op);

            result = ih264d_api_function(
                decoder.handle, &ip, &op);

            check_guard(capacity);

            if(result == IV_FAIL &&
               res->u4_output_present == 0 &&
               res->u4_error_code == 0)
                break;

            assert(result == IV_SUCCESS);
            assert(res->u4_error_code == 0);
            assert(res->u4_output_present != 0);
            assert(res->s_disp_frm_buf.pv_y_buf == output);
            assert(res->s_disp_frm_buf.u4_y_wd == width);
            assert(res->s_disp_frm_buf.u4_y_ht == height);
            assert(res->s_disp_frm_buf.u4_y_strd == width);
            displayed++;
        }

        assert(calls < 64);
        assert(displayed == 15);

        printf("PASS: Decoded and displayed all 15 frames\n");
    }
    else
    {
        assert(rejected);
        assert(decoded == 0);
        assert(displayed == 0);
        assert(decoder.pool.used == static_used);
        assert(decoder.pool.total_allocations ==
               static_allocations);

        puts("PASS: Rejected before dynamic allocation");
    }

    assert(decoder.pool.failed_allocations == 0);
    assert(decoder.pool.invalid_frees == 0);
    assert(vpad_pool_validate(&decoder.pool) == 0);

    printf("Peak pool usage: %zu bytes\n",
           decoder.pool.peak_used);

    assert(vpad_libavc_destroy(&decoder) == 0);
    assert(decoder.pool.used == 0);
    assert(decoder.pool.active_allocations == 0);
    assert(vpad_pool_validate(&decoder.pool) == 0);
    assert(vpad_pool_available(&decoder.pool) ==
           sizeof(memory) - VPAD_POOL_ALIGNMENT);

    free(data);

    puts("PASS: Output boundaries and complete memory recovery");
    puts("");
}

int main(void)
{
    run_case("test-streams/limits-320x240.h264", 320, 240, 1);
    run_case("test-streams/limits-336x240.h264", 320, 240, 0);
    run_case("test-streams/limits-640x360.h264", 640, 360, 1);
    run_case("test-streams/limits-640x368.h264", 640, 360, 0);
    run_case("test-streams/limits-720x480.h264", 720, 480, 1);
    run_case("test-streams/limits-736x480.h264", 720, 480, 0);
    run_case("test-streams/limits-interlaced.h264", 320, 240, 0);

    puts("PASS: All seven resolution enforcement tests");

    return 0;
}
