#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "vpad_libavc.h"

#define WIDTH 320
#define HEIGHT 240
#define FRAME_SIZE (WIDTH * HEIGHT * 2)
#define EXPECTED_FRAMES 150

static unsigned char memory[VPAD_POOL_DEFAULT_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static unsigned char output[FRAME_SIZE]
    __attribute__((aligned(VPAD_POOL_ALIGNMENT)));

static VpadLibavc decoder;
static unsigned int decoded_frames;
static unsigned int output_frames;
static unsigned int flushed_frames;
static unsigned int access_units;
static double decode_seconds;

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

static int decode_call(unsigned char *data,
                       size_t size,
                       unsigned int timestamp,
                       int flushing,
                       FILE *out,
                       size_t *consumed)
{
    ih264d_video_decode_ip_t ip;
    ih264d_video_decode_op_t op;
    ivd_video_decode_ip_t *in = &ip.s_ivd_video_decode_ip_t;
    ivd_video_decode_op_t *res = &op.s_ivd_video_decode_op_t;
    iv_yuv_buf_t *frame = &res->s_disp_frm_buf;
    IV_API_CALL_STATUS_T status;
    clock_t begin;
    unsigned int row;

    memset(&ip, 0, sizeof(ip));
    memset(&op, 0, sizeof(op));
    memset(output, 0xa5, sizeof(output));

    in->u4_size = sizeof(ip);
    in->e_cmd = IVD_CMD_VIDEO_DECODE;
    in->u4_ts = timestamp;
    in->u4_num_Bytes = size;
    in->pv_stream_buffer = data;

    in->s_out_buffer.u4_num_bufs = 1;
    in->s_out_buffer.pu1_bufs[0] = output;
    in->s_out_buffer.u4_min_out_buf_size[0] = sizeof(output);

    res->u4_size = sizeof(op);

    begin = clock();
    status = ih264d_api_function(decoder.handle, &ip, &op);
    decode_seconds += (double)(clock() - begin) / CLOCKS_PER_SEC;

    *consumed = res->u4_num_bytes_consumed;

    if(flushing && status == IV_FAIL &&
       res->u4_output_present == 0 &&
       res->u4_error_code == 0)
        return 1;

    if(status != IV_SUCCESS || res->u4_error_code != 0)
    {
        printf("Decode error: status=%d error=0x%08x ts=%u consumed=%u\n",
               status, res->u4_error_code, timestamp,
               res->u4_num_bytes_consumed);
        return -1;
    }

    if(res->u4_frame_decoded_flag)
        decoded_frames++;

    if(res->u4_output_present)
    {
        if(res->e_output_format != IV_YUV_422ILE ||
           frame->pv_y_buf != output ||
           frame->u4_y_wd != WIDTH ||
           frame->u4_y_ht != HEIGHT ||
           frame->u4_y_strd != WIDTH)
        {
            printf("Unexpected output: format=%d width=%u height=%u stride=%u ptr=%p\n",
                   res->e_output_format,
                   frame->u4_y_wd,
                   frame->u4_y_ht,
                   frame->u4_y_strd,
                   frame->pv_y_buf);
            return -1;
        }

        for(row = 0; row < HEIGHT; row++)
        {
            if(fwrite(output + row * WIDTH * 2,
                      1, WIDTH * 2, out) != WIDTH * 2)
                return -1;
        }

        output_frames++;

        if(flushing)
            flushed_frames++;

        if(output_frames <= 10 || flushing)
            printf("Output frame %u: ts=%u flush=%d\n",
                   output_frames, res->u4_ts, flushing);
    }
    else if(flushing)
    {
        printf("Unexpected successful flush without output\n");
        return -1;
    }

    if(vpad_pool_validate(&decoder.pool) != 0)
    {
        printf("Memory pool corruption detected\n");
        return -1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    FILE *in = NULL;
    FILE *out = NULL;
    unsigned char *data = NULL;
    long length;
    size_t size, pos, end, consumed;
    int result;
    int exit_code = EXIT_FAILURE;
    int created = 0;
    unsigned int flush_calls;

    unsigned int pass;
    size_t static_used;
    unsigned int static_allocations;
    ih264d_ctl_getstatus_op_t status;

    if(argc != 3)
    {
        printf("Usage: %s input.h264 output.uyvy\n", argv[0]);
        return EXIT_FAILURE;
    }

    in = fopen(argv[1], "rb");
    if(!in)
        goto cleanup;

    if(fseek(in, 0, SEEK_END) != 0)
        goto cleanup;

    length = ftell(in);
    if(length <= 0 || length > 16 * 1024 * 1024)
        goto cleanup;

    size = (size_t)length;
    rewind(in);

    data = calloc(1, size + 128);
    if(!data || fread(data, 1, size, in) != size)
        goto cleanup;

    out = fopen(argv[2], "wb");
    if(!out)
        goto cleanup;

    result = vpad_libavc_create(&decoder, memory, sizeof(memory));

    if(result != 0)
    {
        printf("CREATE failed: %d error=0x%08x\n",
               result, decoder.last_error);
        goto cleanup;
    }

    created = 1;

    printf("Input bytes: %zu\n", size);
    printf("Static pool usage: %zu bytes\n", decoder.pool.used);

    if(find_aud(data, size, 0) != 0)
    {
        printf("Expected initial access unit delimiter\n");
        goto cleanup;
    }

    static_used = decoder.pool.used;
    static_allocations = decoder.pool.active_allocations;

    for(pass = 0; pass <= 3; pass++)
    {
        printf("\n=== DECODE PASS %u ===\n", pass);

        decoded_frames = 0;
        output_frames = 0;
        flushed_frames = 0;
        access_units = 0;
        decode_seconds = 0;

        pos = 0;

    while(pos < size && (pass != 0 || access_units < 30))
    {
        end = find_aud(data, size, pos + 4);

        access_units++;

        while(pos < end)
        {
            result = decode_call(data + pos, end - pos,
                                 access_units, 0, out, &consumed);

            if(result != 0)
                goto cleanup;

            if(consumed == 0 || consumed > end - pos)
            {
                printf("Invalid input consumption: %zu of %zu\n",
                       consumed, end - pos);
                goto cleanup;
            }

            pos += consumed;
        }
    }

    printf("\n=== FLUSH ===\n");

    if(pass == 0)
    {
        printf("Interrupted stream: decoded=%u output=%u\n",
               decoded_frames, output_frames);

        if(decoded_frames != 30 ||
           output_frames != 28 ||
           decoder.pool.used <= static_used)
        {
            printf("FAIL: Expected two pending pictures\n");
            goto cleanup;
        }

        if(vpad_libavc_reset(&decoder) != 0 ||
           decoder.pool.used != static_used ||
           decoder.pool.active_allocations != static_allocations ||
           decoder.pool.failed_allocations != 0 ||
           decoder.pool.invalid_frees != 0 ||
           vpad_pool_validate(&decoder.pool) != 0)
        {
            printf("FAIL: Interrupted stream RESET\n");
            goto cleanup;
        }

        if(vpad_libavc_get_status(&decoder, &status) != 0 ||
           status.s_ivd_ctl_getstatus_op_t.u4_pic_wd != 0 ||
           status.s_ivd_ctl_getstatus_op_t.u4_pic_ht != 0)
        {
            printf("FAIL: Interrupted stream RESET status\n");
            goto cleanup;
        }

        if(fseek(out, 0, SEEK_SET) != 0)
            goto cleanup;

        printf("PASS: RESET discarded pending pictures\n");
        printf("PASS: RESET recovered dynamic memory\n");
        continue;
    }

    if(vpad_libavc_flush(&decoder) != 0)
    {
        printf("FLUSH wrapper failed\n");
        goto cleanup;
    }

    for(flush_calls = 0; flush_calls < 64; flush_calls++)
    {
        result = decode_call(NULL, 0, 0, 1, out, &consumed);

        if(result == 1)
            break;

        if(result != 0)
            goto cleanup;
    }

    if(flush_calls == 64)
    {
        printf("Flush iteration limit exceeded\n");
        goto cleanup;
    }

    printf("\n=== DECODE SUMMARY ===\n");
    printf("Access units: %u\n", access_units);
    printf("Decoded frames: %u\n", decoded_frames);
    printf("Output frames: %u\n", output_frames);
    printf("Flushed frames: %u\n", flushed_frames);
    printf("Output bytes: %zu\n",
           (size_t)output_frames * FRAME_SIZE);
    printf("Decode CPU seconds: %.3f\n", decode_seconds);

    if(decode_seconds > 0)
        printf("Decode FPS: %.2f\n",
               output_frames / decode_seconds);

    printf("Current pool usage: %zu bytes\n", decoder.pool.used);
    printf("Peak pool usage: %zu bytes\n", decoder.pool.peak_used);
    printf("Active allocations: %u\n", decoder.pool.active_allocations);
    printf("Failed allocations: %u\n", decoder.pool.failed_allocations);
    printf("Invalid frees: %u\n", decoder.pool.invalid_frees);

        if(access_units != EXPECTED_FRAMES ||
           decoded_frames != EXPECTED_FRAMES ||
           output_frames != EXPECTED_FRAMES ||
           flushed_frames != 2 ||
           decoder.pool.failed_allocations != 0 ||
           decoder.pool.invalid_frees != 0)
        {
            printf("FAIL: Decode or flush verification\n");
            goto cleanup;
        }

        printf("PASS: Decode and flush pass %u\n", pass);

        if(vpad_libavc_reset(&decoder) != 0)
        {
            printf("FAIL: RESET error=0x%08x\n",
                   decoder.last_error);
            goto cleanup;
        }

        if(decoder.pool.used != static_used ||
           decoder.pool.active_allocations != static_allocations ||
           decoder.pool.invalid_frees != 0 ||
           vpad_pool_validate(&decoder.pool) != 0)
        {
            printf("FAIL: RESET memory recovery\n");
            goto cleanup;
        }

        if(vpad_libavc_get_status(&decoder, &status) != 0 ||
           status.s_ivd_ctl_getstatus_op_t.u4_pic_wd != 0 ||
           status.s_ivd_ctl_getstatus_op_t.u4_pic_ht != 0)
        {
            printf("FAIL: RESET picture status\n");
            goto cleanup;
        }

        printf("PASS: RESET restored static pool usage: %zu bytes\n",
               decoder.pool.used);
        printf("PASS: RESET cleared picture dimensions\n");
    }

    exit_code = EXIT_SUCCESS;

cleanup:

    if(created)
    {
        result = vpad_libavc_destroy(&decoder);

        printf("\n=== DELETE ===\n");
        printf("DELETE result: %d\n", result);
        printf("Remaining allocations: %u\n",
               decoder.pool.active_allocations);
        printf("Available pool memory: %zu bytes\n",
               vpad_pool_available(&decoder.pool));
        printf("Pool validation: %d\n",
               vpad_pool_validate(&decoder.pool));

        if(result != 0)
            exit_code = EXIT_FAILURE;
    }

    if(in)
        fclose(in);

    if(out && fclose(out) != 0)
        exit_code = EXIT_FAILURE;

    free(data);

    printf("\n%s: H.264 decode test\n",
           exit_code == EXIT_SUCCESS ? "PASS" : "FAIL");

    return exit_code;
}
