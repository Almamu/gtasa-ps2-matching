#include "jpeglib.h"

typedef void (*UpsampleComponent)(j_decompress_ptr, jpeg_component_info *, JSAMPARRAY, JSAMPARRAY *);

struct jpeg_separate_upsampler
{
    jpeg_upsampler pub;
    JSAMPARRAY color_buf[4];
    UpsampleComponent methods[4];
    int next_row_out;
    JDIMENSION rows_to_go;
    int rowgroup_height[4];
    unsigned char h_expand[4];
    unsigned char v_expand[4];
};

extern "C" void start_pass_upsample(j_decompress_ptr cinfo)
{
    jpeg_separate_upsampler *upsample = reinterpret_cast<jpeg_separate_upsampler *>(cinfo->upsample);
    upsample->next_row_out = cinfo->max_v_samp_factor;
    upsample->rows_to_go = cinfo->output_height;
}

extern "C" void sep_upsample(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION *in_rows,
                              JDIMENSION, JSAMPARRAY output, JDIMENSION *out_rows, JDIMENSION capacity)
{
    jpeg_separate_upsampler *upsample = reinterpret_cast<jpeg_separate_upsampler *>(cinfo->upsample);
    int i;
    jpeg_component_info *component;
    JDIMENSION rows;
    if (upsample->next_row_out >= cinfo->max_v_samp_factor)
    {
        for (i = 0, component = cinfo->comp_info; i < cinfo->num_components; ++i, ++component)
            upsample->methods[i](cinfo, component, input[i] + (*in_rows * upsample->rowgroup_height[i]),
                                 &upsample->color_buf[i]);
        upsample->next_row_out = 0;
    }
    rows = cinfo->max_v_samp_factor - upsample->next_row_out;
    if (rows > upsample->rows_to_go)
        rows = upsample->rows_to_go;
    capacity -= *out_rows;
    if (rows > capacity)
        rows = capacity;
    cinfo->cconvert->color_convert(cinfo, upsample->color_buf, upsample->next_row_out, output + *out_rows, rows);
    *out_rows += rows;
    upsample->rows_to_go -= rows;
    upsample->next_row_out += rows;
    if (upsample->next_row_out >= cinfo->max_v_samp_factor)
        ++*in_rows;
}

extern "C" void fullsize_upsample(j_decompress_ptr, jpeg_component_info *, JSAMPARRAY input, JSAMPARRAY *output)
{
    *output = input;
}

extern "C" void noop_upsample(j_decompress_ptr, jpeg_component_info *, JSAMPARRAY, JSAMPARRAY *output)
{
    *output = NULL;
}

extern "C" void jcopy_sample_rows(JSAMPARRAY, int, JSAMPARRAY, int, int, JDIMENSION);
extern "C" long long jround_up(long long, long long);

extern "C" void int_upsample(j_decompress_ptr cinfo, jpeg_component_info *component,
                              JSAMPARRAY input, JSAMPARRAY *output)
{
    jpeg_separate_upsampler *upsample = reinterpret_cast<jpeg_separate_upsampler *>(cinfo->upsample);
    JSAMPARRAY buffer = *output;
    JSAMPROW in, out;
    JSAMPLE value;
    int x;
    JSAMPROW end;
    int h, v;
    int in_row, out_row;
    h = upsample->h_expand[component->component_index];
    v = upsample->v_expand[component->component_index];
    in_row = out_row = 0;
    while (out_row < cinfo->max_v_samp_factor)
    {
        in = input[in_row];
        out = buffer[out_row];
        end = out + cinfo->output_width;
        while (out < end)
        {
            value = *in++;
            for (x = h; x > 0; --x)
                *out++ = value;
        }
        if (v > 1)
            jcopy_sample_rows(buffer, out_row, buffer, out_row + 1, v - 1, cinfo->output_width);
        ++in_row;
        out_row += v;
    }
}

extern "C" void h2v1_upsample(j_decompress_ptr cinfo, jpeg_component_info *, JSAMPARRAY input, JSAMPARRAY *output)
{
    JSAMPARRAY buffer = *output;
    JSAMPROW in;
    JSAMPROW out;
    JSAMPROW end;
    int row;
    for (row = 0; row < cinfo->max_v_samp_factor; ++row)
    {
        in = input[row];
        out = buffer[row];
        end = out + cinfo->output_width;
        while (out < end)
        {
            JSAMPLE value = *in++;
            *out++ = value;
            *out++ = value;
        }
    }
}

extern "C" void h2v2_upsample(j_decompress_ptr cinfo, jpeg_component_info *, JSAMPARRAY input, JSAMPARRAY *output)
{
    JSAMPARRAY buffer = *output;
    JSAMPROW in, out, end;
    JSAMPLE value;
    int in_row, out_row;
    in_row = out_row = 0;
    while (out_row < cinfo->max_v_samp_factor)
    {
        in = input[in_row];
        out = buffer[out_row];
        end = out + cinfo->output_width;
        while (out < end)
        {
            value = *in++;
            *out++ = value;
            *out++ = value;
        }
        jcopy_sample_rows(buffer, out_row, buffer, out_row + 1, 1, cinfo->output_width);
        ++in_row;
        out_row += 2;
    }
}

extern "C" void h2v1_fancy_upsample(j_decompress_ptr cinfo, jpeg_component_info *component,
                              JSAMPARRAY input, JSAMPARRAY *output)
{
    JSAMPARRAY buffer = *output;
    JSAMPROW in, out;
    int value;
    JDIMENSION column;
    int row;
    for (row = 0; row < cinfo->max_v_samp_factor; ++row)
    {
        in = input[row];
        out = buffer[row];
        value = *in++;
        *out++ = value;
        *out++ = (value * 3 + *in + 2) >> 2;
        for (column = component->downsampled_width - 2; column > 0; --column)
        {
            value = *in++ * 3;
            *out++ = (value + in[-2] + 1) >> 2;
            *out++ = (value + *in + 2) >> 2;
        }
        value = *in;
        *out++ = (value * 3 + in[-1] + 1) >> 2;
        *out++ = value;
    }
}

extern "C" void h2v2_fancy_upsample(j_decompress_ptr cinfo, jpeg_component_info *component,
                              JSAMPARRAY input, JSAMPARRAY *output)
{
    JSAMPARRAY buffer = *output;
    JSAMPROW near_row, far_row, out;
    int current, previous, following;
    JDIMENSION column;
    int input_row, output_row, vertical;
    input_row = output_row = 0;
    while (output_row < cinfo->max_v_samp_factor)
    {
        for (vertical = 0; vertical < 2; ++vertical)
        {
            near_row = input[input_row];
            if (vertical == 0)
                far_row = input[input_row - 1];
            else
                far_row = input[input_row + 1];
            out = buffer[output_row++];
            current = *near_row++ * 3 + *far_row++;
            following = *near_row++ * 3 + *far_row++;
            *out++ = (current * 4 + 8) >> 4;
            *out++ = (current * 3 + following + 7) >> 4;
            previous = current;
            current = following;
            for (column = component->downsampled_width - 2; column > 0; --column)
            {
                following = *near_row++ * 3 + *far_row++;
                *out++ = (current * 3 + previous + 8) >> 4;
                *out++ = (current * 3 + following + 7) >> 4;
                previous = current;
                current = following;
            }
            *out++ = (current * 3 + previous + 8) >> 4;
            *out++ = (current * 4 + 7) >> 4;
        }
        ++input_row;
    }
}

extern "C" void jinit_upsampler(j_decompress_ptr cinfo)
{
    enum { JPOOL_IMAGE = 1, JERR_CCIR601_NOTIMPL = 25, JERR_FRACT_SAMPLE_NOTIMPL = 38 };
    jpeg_separate_upsampler *upsample;
    int ci;
    jpeg_component_info *component;
    boolean need_buffer, fancy;
    int in_h, in_v, out_h, out_v;
    upsample = static_cast<jpeg_separate_upsampler *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_separate_upsampler)));
    cinfo->upsample = &upsample->pub;
    upsample->pub.start_pass = start_pass_upsample;
    upsample->pub.upsample = sep_upsample;
    upsample->pub.need_context_rows = FALSE;
    if (cinfo->CCIR601_sampling)
    {
        cinfo->err->msg_code = JERR_CCIR601_NOTIMPL;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    fancy = cinfo->do_fancy_upsampling && cinfo->min_DCT_scaled_size > 1;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        in_h = (component->h_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        in_v = (component->v_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        out_h = cinfo->max_h_samp_factor;
        out_v = cinfo->max_v_samp_factor;
        upsample->rowgroup_height[ci] = in_v;
        need_buffer = TRUE;
        if (!component->component_needed)
        {
            upsample->methods[ci] = noop_upsample;
            need_buffer = FALSE;
        }
        else if (in_h == out_h && in_v == out_v)
        {
            upsample->methods[ci] = fullsize_upsample;
            need_buffer = FALSE;
        }
        else if (in_h * 2 == out_h && in_v == out_v)
        {
            if (fancy && component->downsampled_width > 2)
                upsample->methods[ci] = h2v1_fancy_upsample;
            else
                upsample->methods[ci] = h2v1_upsample;
        }
        else if (in_h * 2 == out_h && in_v * 2 == out_v)
        {
            if (fancy && component->downsampled_width > 2)
            {
                upsample->methods[ci] = h2v2_fancy_upsample;
                upsample->pub.need_context_rows = TRUE;
            }
            else
                upsample->methods[ci] = h2v2_upsample;
        }
        else if (out_h % in_h == 0 && out_v % in_v == 0)
        {
            upsample->methods[ci] = int_upsample;
            upsample->h_expand[ci] = out_h / in_h;
            upsample->v_expand[ci] = out_v / in_v;
        }
        else
        {
            cinfo->err->msg_code = JERR_FRACT_SAMPLE_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        if (need_buffer)
            upsample->color_buf[ci] = cinfo->mem->alloc_sarray(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE,
                static_cast<JDIMENSION>(jround_up(cinfo->output_width, cinfo->max_h_samp_factor)),
                cinfo->max_v_samp_factor);
    }
}
