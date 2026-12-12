#include "jpeglib.h"

struct jpeg_color_deconverter
{
    void (*start_pass)(j_decompress_ptr);
    void (*color_convert)(j_decompress_ptr, JSAMPIMAGE, JDIMENSION, JSAMPARRAY, int);
};

struct jpeg_color_deconverter_impl
{
    jpeg_color_deconverter pub;
    int *Cr_r_tab;
    int *Cb_b_tab;
    int *Cr_g_tab;
    int *Cb_g_tab;
};

extern "C" void jcopy_sample_rows(JSAMPARRAY, int, JSAMPARRAY, int, int, JDIMENSION);

extern "C" void ycc_rgb_convert(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                                JSAMPARRAY output, int rows)
{
    jpeg_color_deconverter_impl *converter = reinterpret_cast<jpeg_color_deconverter_impl *>(cinfo->cconvert);
    int y, cb, cr;
    JSAMPROW dest;
    JSAMPROW luma, blueDifference, redDifference;
    JDIMENSION column;
    const JDIMENSION columns = cinfo->output_width;
    JSAMPLE *limit = cinfo->sample_range_limit;
    int *red = converter->Cr_r_tab;
    int *blue = converter->Cb_b_tab;
    int *greenCr = converter->Cr_g_tab;
    int *greenCb = converter->Cb_g_tab;
    while (--rows >= 0)
    {
        luma = input[0][inputRow];
        blueDifference = input[1][inputRow];
        redDifference = input[2][inputRow];
        ++inputRow;
        dest = *output++;
        for (column = 0; column < columns; ++column)
        {
            y = luma[column];
            cb = blueDifference[column];
            cr = redDifference[column];
            dest[0] = limit[y + red[cr]];
            dest[1] = limit[y + ((greenCb[cb] + greenCr[cr]) >> 16)];
            dest[2] = limit[y + blue[cb]];
            dest += 4;
        }
    }
}

extern "C" void null_convert(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                             JSAMPARRAY output, int rows)
{
    JSAMPROW src;
    JSAMPROW dest;
    JDIMENSION column;
    int count = cinfo->num_components;
    JDIMENSION width = cinfo->output_width;
    int component;
    while (--rows >= 0)
    {
        for (component = 0; component < count; ++component)
        {
            src = input[component][inputRow];
            dest = output[0] + component;
            for (column = width; column > 0; --column)
            {
                *dest = *src++;
                dest += count;
            }
        }
        ++inputRow;
        ++output;
    }
}

extern "C" void grayscale_convert(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                                  JSAMPARRAY output, int rows)
{
    jcopy_sample_rows(input[0], inputRow, output, 0, rows, cinfo->output_width);
}

extern "C" void gray_rgb_convert(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                                 JSAMPARRAY output, int rows)
{
    JSAMPROW src, dest;
    JDIMENSION column;
    JDIMENSION columns = cinfo->output_width;
    while (--rows >= 0)
    {
        src = input[0][inputRow++];
        dest = *output++;
        for (column = 0; column < columns; ++column)
        {
            dest[0] = dest[1] = dest[2] = src[column];
            dest += 4;
        }
    }
}

extern "C" void ycck_cmyk_convert(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                                  JSAMPARRAY output, int rows)
{
    jpeg_color_deconverter_impl *converter = reinterpret_cast<jpeg_color_deconverter_impl *>(cinfo->cconvert);
    int y, cb, cr;
    JSAMPROW dest;
    JSAMPROW luma, blueDifference, redDifference, black;
    JDIMENSION column;
    JDIMENSION columns = cinfo->output_width;
    JSAMPLE *limit = cinfo->sample_range_limit;
    int *red = converter->Cr_r_tab;
    int *blue = converter->Cb_b_tab;
    int *greenCr = converter->Cr_g_tab;
    int *greenCb = converter->Cb_g_tab;
    while (--rows >= 0)
    {
        luma = input[0][inputRow];
        blueDifference = input[1][inputRow];
        redDifference = input[2][inputRow];
        black = input[3][inputRow];
        ++inputRow;
        dest = *output++;
        for (column = 0; column < columns; ++column)
        {
            y = luma[column];
            cb = blueDifference[column];
            cr = redDifference[column];
            dest[0] = limit[255 - (y + red[cr])];
            dest[1] = limit[255 - (y + ((greenCb[cb] + greenCr[cr]) >> 16))];
            dest[2] = limit[255 - (y + blue[cb])];
            dest[3] = black[column];
            dest += 4;
        }
    }
}

extern "C" void start_pass_dcolor(j_decompress_ptr)
{
}

static inline void build_ycc_rgb_table(j_decompress_ptr cinfo)
{
    enum
    {
        JPOOL_IMAGE = 1,
        MAX_SAMPLE = 255,
        SAMPLE_COUNT = MAX_SAMPLE + 1,
        CENTER_SAMPLE = 128,
        HALF = 1 << 15,
        CR_TO_RED = static_cast<int>(1.40200 * 65536 + 0.5),
        CB_TO_BLUE = static_cast<int>(1.77200 * 65536 + 0.5),
        CR_TO_GREEN = -static_cast<int>(0.71414 * 65536 + 0.5),
        CB_TO_GREEN = -static_cast<int>(0.34414 * 65536 + 0.5),
    };
    jpeg_color_deconverter_impl *converter = reinterpret_cast<jpeg_color_deconverter_impl *>(cinfo->cconvert);
    converter->Cr_r_tab = static_cast<int *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, SAMPLE_COUNT * sizeof(int)));
    converter->Cb_b_tab = static_cast<int *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, SAMPLE_COUNT * sizeof(int)));
    converter->Cr_g_tab = static_cast<int *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, SAMPLE_COUNT * sizeof(int)));
    converter->Cb_g_tab = static_cast<int *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, SAMPLE_COUNT * sizeof(int)));
    int i, x;
    for (i = 0, x = -CENTER_SAMPLE; i <= MAX_SAMPLE; ++i, ++x)
    {
        converter->Cr_r_tab[i] = (CR_TO_RED * x + HALF) >> 16;
        converter->Cb_b_tab[i] = (CB_TO_BLUE * x + HALF) >> 16;
        converter->Cr_g_tab[i] = CR_TO_GREEN * x;
        converter->Cb_g_tab[i] = CB_TO_GREEN * x + HALF;
    }
}

extern "C" void jinit_color_deconverter(j_decompress_ptr cinfo)
{
    enum
    {
        JPOOL_IMAGE = 1,
        JERR_BAD_J_COLORSPACE = 10,
        JERR_CONVERSION_NOTIMPL = 27,
    };
    jpeg_color_deconverter_impl *converter = static_cast<jpeg_color_deconverter_impl *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_color_deconverter_impl)));
    cinfo->cconvert = &converter->pub;
    converter->pub.start_pass = start_pass_dcolor;

    switch (cinfo->jpeg_color_space)
    {
    case JCS_GRAYSCALE:
        if (cinfo->num_components != 1)
        {
            cinfo->err->msg_code = JERR_BAD_J_COLORSPACE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    case JCS_RGB:
    case JCS_YCbCr:
        if (cinfo->num_components != 3)
        {
            cinfo->err->msg_code = JERR_BAD_J_COLORSPACE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    case JCS_CMYK:
    case JCS_YCCK:
        if (cinfo->num_components != 4)
        {
            cinfo->err->msg_code = JERR_BAD_J_COLORSPACE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    default:
        if (cinfo->num_components < 1)
        {
            cinfo->err->msg_code = JERR_BAD_J_COLORSPACE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    }

    switch (cinfo->out_color_space)
    {
    case JCS_GRAYSCALE:
        cinfo->out_color_components = 1;
        if (cinfo->jpeg_color_space == JCS_GRAYSCALE || cinfo->jpeg_color_space == JCS_YCbCr)
        {
            converter->pub.color_convert = grayscale_convert;
            for (int i = 1; i < cinfo->num_components; ++i)
                cinfo->comp_info[i].component_needed = FALSE;
        }
        else
        {
            cinfo->err->msg_code = JERR_CONVERSION_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    case JCS_RGB:
        cinfo->out_color_components = 4;
        if (cinfo->jpeg_color_space == JCS_YCbCr)
        {
            converter->pub.color_convert = ycc_rgb_convert;
            build_ycc_rgb_table(cinfo);
        }
        else if (cinfo->jpeg_color_space == JCS_GRAYSCALE)
            converter->pub.color_convert = gray_rgb_convert;
        else
        {
            cinfo->err->msg_code = JERR_CONVERSION_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    case JCS_CMYK:
        cinfo->out_color_components = 4;
        if (cinfo->jpeg_color_space == JCS_YCCK)
        {
            converter->pub.color_convert = ycck_cmyk_convert;
            build_ycc_rgb_table(cinfo);
        }
        else if (cinfo->jpeg_color_space == JCS_CMYK)
            converter->pub.color_convert = null_convert;
        else
        {
            cinfo->err->msg_code = JERR_CONVERSION_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    default:
        if (cinfo->out_color_space == cinfo->jpeg_color_space)
        {
            cinfo->out_color_components = cinfo->num_components;
            converter->pub.color_convert = null_convert;
        }
        else
        {
            cinfo->err->msg_code = JERR_CONVERSION_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        break;
    }

    if (cinfo->quantize_colors)
        cinfo->output_components = 1;
    else
        cinfo->output_components = cinfo->out_color_components;
}
