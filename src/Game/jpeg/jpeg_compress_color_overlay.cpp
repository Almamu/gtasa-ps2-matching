#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_IN_COLORSPACE = 9, JERR_BAD_J_COLORSPACE = 10,
       JERR_CONVERSION_NOTIMPL = 27, BITS = 16, ONE_HALF = 1 << (BITS - 1),
       MAX_SAMPLE = 255, CENTER_SAMPLE = 128, SAMPLES = MAX_SAMPLE + 1,
       R_Y = 0, G_Y = SAMPLES, B_Y = 2 * SAMPLES,
       R_CB = 3 * SAMPLES, G_CB = 4 * SAMPLES, B_CB = 5 * SAMPLES,
       R_CR = B_CB, G_CR = 6 * SAMPLES, B_CR = 7 * SAMPLES, RGB_PIXELS = 4 };

struct jpeg_color_converter_impl
{
    jpeg_color_converter pub;
    int *rgb_ycc_table;
};

#define FIX(x) static_cast<int>((x) * (1 << BITS) + 0.5)

extern "C" void rgb_ycc_start(j_compress_ptr cinfo)
{
    jpeg_color_converter_impl *converter = reinterpret_cast<jpeg_color_converter_impl *>(cinfo->cconvert);
    int *table;
    int i;
    table = converter->rgb_ycc_table = static_cast<int *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE,
                            8 * SAMPLES * sizeof(int)));

    for (i = 0; i <= MAX_SAMPLE; ++i)
    {
        table[i + R_Y] = FIX(0.29900) * i;
        table[i + G_Y] = FIX(0.58700) * i;
        table[i + B_Y] = FIX(0.11400) * i + ONE_HALF;
        table[i + R_CB] = -FIX(0.16874) * i;
        table[i + G_CB] = -FIX(0.33126) * i;
        table[i + B_CB] = FIX(0.50000) * i + (CENTER_SAMPLE << BITS) + ONE_HALF - 1;
        table[i + G_CR] = -FIX(0.41869) * i;
        table[i + B_CR] = -FIX(0.08131) * i;
    }
}

#undef FIX

extern "C" void rgb_ycc_convert(j_compress_ptr cinfo, JSAMPARRAY input, JSAMPIMAGE output,
                              JDIMENSION output_row, int rows)
{
    jpeg_color_converter_impl *converter = reinterpret_cast<jpeg_color_converter_impl *>(cinfo->cconvert);
    int r, g, b;
    int *table = converter->rgb_ycc_table;
    JSAMPROW in, y, cb, cr;
    JDIMENSION col;
    JDIMENSION width = cinfo->image_width;
    while (--rows >= 0)
    {
        in = *input++;
        y = output[0][output_row];
        cb = output[1][output_row];
        cr = output[2][output_row];
        ++output_row;
        for (col = 0; col < width; ++col)
        {
            r = in[0];
            g = in[1];
            b = in[2];
            in += RGB_PIXELS;
            y[col] = (table[r + R_Y] + table[g + G_Y] + table[b + B_Y]) >> BITS;
            cb[col] = (table[r + R_CB] + table[g + G_CB] + table[b + B_CB]) >> BITS;
            cr[col] = (table[r + R_CR] + table[g + G_CR] + table[b + B_CR]) >> BITS;
        }
    }
}

extern "C" void rgb_gray_convert(j_compress_ptr cinfo, JSAMPARRAY input, JSAMPIMAGE output,
                              JDIMENSION output_row, int rows)
{
    jpeg_color_converter_impl *converter = reinterpret_cast<jpeg_color_converter_impl *>(cinfo->cconvert);
    int r, g, b;
    int *table = converter->rgb_ycc_table;
    JSAMPROW in, y;
    JDIMENSION col;
    JDIMENSION width = cinfo->image_width;
    while (--rows >= 0)
    {
        in = *input++;
        y = output[0][output_row++];
        for (col = 0; col < width; ++col)
        {
            r = in[0];
            g = in[1];
            b = in[2];
            in += RGB_PIXELS;
            y[col] = (table[r + R_Y] + table[g + G_Y] + table[b + B_Y]) >> BITS;
        }
    }
}

extern "C" void cmyk_ycck_convert(j_compress_ptr cinfo, JSAMPARRAY input, JSAMPIMAGE output,
                              JDIMENSION output_row, int rows)
{
    jpeg_color_converter_impl *converter = reinterpret_cast<jpeg_color_converter_impl *>(cinfo->cconvert);
    int r, g, b;
    int *table = converter->rgb_ycc_table;
    JSAMPROW in, y, cb, cr, black;
    JDIMENSION col;
    JDIMENSION width = cinfo->image_width;
    while (--rows >= 0)
    {
        in = *input++;
        y = output[0][output_row];
        cb = output[1][output_row];
        cr = output[2][output_row];
        black = output[3][output_row];
        ++output_row;
        for (col = 0; col < width; ++col)
        {
            r = MAX_SAMPLE - in[0];
            g = MAX_SAMPLE - in[1];
            b = MAX_SAMPLE - in[2];
            black[col] = in[3];
            in += 4;
            y[col] = (table[r + R_Y] + table[g + G_Y] + table[b + B_Y]) >> BITS;
            cb[col] = (table[r + R_CB] + table[g + G_CB] + table[b + B_CB]) >> BITS;
            cr[col] = (table[r + R_CR] + table[g + G_CR] + table[b + B_CR]) >> BITS;
        }
    }
}

extern "C" void compress_grayscale_convert(j_compress_ptr cinfo, JSAMPARRAY input, JSAMPIMAGE output,
                              JDIMENSION output_row, int rows)
{
    JSAMPROW in, out;
    JDIMENSION col;
    JDIMENSION width = cinfo->image_width;
    int components = cinfo->input_components;
    while (--rows >= 0)
    {
        in = *input++;
        out = output[0][output_row++];
        for (col = 0; col < width; ++col)
        {
            out[col] = in[0];
            in += components;
        }
    }
}

extern "C" void null_compress_convert(j_compress_ptr cinfo, JSAMPARRAY input, JSAMPIMAGE output,
                              JDIMENSION output_row, int rows)
{
    JSAMPROW in, out;
    JDIMENSION col;
    int ci;
    int components = cinfo->num_components;
    JDIMENSION width = cinfo->image_width;
    while (--rows >= 0)
    {
        for (ci = 0; ci < components; ++ci)
        {
            in = *input;
            out = output[ci][output_row];
            for (col = 0; col < width; ++col)
            {
                out[col] = in[ci];
                in += components;
            }
        }
        ++input;
        ++output_row;
    }
}

extern "C" void start_pass_compress_color(j_compress_ptr)
{
}

extern "C" void jinit_color_converter(j_compress_ptr cinfo)
{
    jpeg_color_converter_impl *converter = static_cast<jpeg_color_converter_impl *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_color_converter_impl)));
    cinfo->cconvert = &converter->pub;
    converter->pub.start_pass = start_pass_compress_color;

#define COLOR_ERROR(error) \
    { \
        cinfo->err->msg_code = error; \
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo)); \
    }

    switch (cinfo->in_color_space)
    {
    case JCS_GRAYSCALE:
        if (cinfo->input_components != 1)
            COLOR_ERROR(JERR_BAD_IN_COLORSPACE)
        break;
    case JCS_RGB:
        if (cinfo->input_components != RGB_PIXELS)
            COLOR_ERROR(JERR_BAD_IN_COLORSPACE)
        break;
    case JCS_YCbCr:
        if (cinfo->input_components != 3)
            COLOR_ERROR(JERR_BAD_IN_COLORSPACE)
        break;
    case JCS_CMYK:
    case JCS_YCCK:
        if (cinfo->input_components != 4)
            COLOR_ERROR(JERR_BAD_IN_COLORSPACE)
        break;
    default:
        if (cinfo->input_components < 1)
            COLOR_ERROR(JERR_BAD_IN_COLORSPACE)
        break;
    }

    switch (cinfo->jpeg_color_space)
    {
    case JCS_GRAYSCALE:
        if (cinfo->num_components != 1)
            COLOR_ERROR(JERR_BAD_J_COLORSPACE)
        if (cinfo->in_color_space == JCS_GRAYSCALE)
            converter->pub.color_convert = compress_grayscale_convert;
        else if (cinfo->in_color_space == JCS_RGB)
        {
            converter->pub.start_pass = rgb_ycc_start;
            converter->pub.color_convert = rgb_gray_convert;
        }
        else if (cinfo->in_color_space == JCS_YCbCr)
            converter->pub.color_convert = compress_grayscale_convert;
        else
            COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        break;

    case JCS_RGB:
        if (cinfo->num_components != 3)
            COLOR_ERROR(JERR_BAD_J_COLORSPACE)
        COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        break;

    case JCS_YCbCr:
        if (cinfo->num_components != 3)
            COLOR_ERROR(JERR_BAD_J_COLORSPACE)
        if (cinfo->in_color_space == JCS_RGB)
        {
            converter->pub.start_pass = rgb_ycc_start;
            converter->pub.color_convert = rgb_ycc_convert;
        }
        else if (cinfo->in_color_space == JCS_YCbCr)
            converter->pub.color_convert = null_compress_convert;
        else
            COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        break;

    case JCS_CMYK:
        if (cinfo->num_components != 4)
            COLOR_ERROR(JERR_BAD_J_COLORSPACE)
        if (cinfo->in_color_space == JCS_CMYK)
            converter->pub.color_convert = null_compress_convert;
        else
            COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        break;

    case JCS_YCCK:
        if (cinfo->num_components != 4)
            COLOR_ERROR(JERR_BAD_J_COLORSPACE)
        if (cinfo->in_color_space == JCS_CMYK)
        {
            converter->pub.start_pass = rgb_ycc_start;
            converter->pub.color_convert = cmyk_ycck_convert;
        }
        else if (cinfo->in_color_space == JCS_YCCK)
            converter->pub.color_convert = null_compress_convert;
        else
            COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        break;

    default:
        if (cinfo->jpeg_color_space != cinfo->in_color_space || cinfo->num_components != cinfo->input_components)
            COLOR_ERROR(JERR_CONVERSION_NOTIMPL)
        converter->pub.color_convert = null_compress_convert;
        break;
    }

#undef COLOR_ERROR
}
