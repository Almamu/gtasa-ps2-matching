#include "jpeglib.h"

typedef void (*DownsampleComponent)(j_compress_ptr, jpeg_component_info *, JSAMPARRAY, JSAMPARRAY);

struct jpeg_component_downsampler
{
    jpeg_downsampler pub;
    DownsampleComponent methods[4];
};

extern "C" void start_pass_downsample(j_compress_ptr)
{
}

extern "C" void sep_downsample(j_compress_ptr cinfo, JSAMPIMAGE input, JDIMENSION inputRow,
                               JSAMPIMAGE output, JDIMENSION outputGroup)
{
    jpeg_component_downsampler *downsampler = reinterpret_cast<jpeg_component_downsampler *>(cinfo->downsample);
    int index;
    jpeg_component_info *component;
    for (index = 0, component = cinfo->comp_info; index < cinfo->num_components; ++index, ++component)
    {
        JSAMPARRAY inRows = input[index] + inputRow;
        JSAMPARRAY outRows = output[index] + outputGroup * component->v_samp_factor;
        downsampler->methods[index](cinfo, component, inRows, outRows);
    }
}

extern "C" void jcopy_sample_rows(JSAMPARRAY, int, JSAMPARRAY, int, int, JDIMENSION);

static inline void expand_right_edge(JSAMPARRAY image, int rows, JDIMENSION inputCols, JDIMENSION outputCols)
{
    JSAMPROW sample;
    JSAMPLE edge;
    int remaining;
    int row;
    int extra;
    extra = (int)(outputCols - inputCols);
    if (extra > 0)
    {
        for (row = 0; row < rows; ++row)
        {
            sample = image[row] + inputCols;
            edge = sample[-1];
            for (remaining = extra; remaining > 0; --remaining)
                *sample++ = edge;
        }
    }
}

extern "C" void fullsize_downsample(j_compress_ptr cinfo, jpeg_component_info *component,
                                    JSAMPARRAY input, JSAMPARRAY output)
{
    jcopy_sample_rows(input, 0, output, 0, cinfo->max_v_samp_factor, cinfo->image_width);
    expand_right_edge(output, cinfo->max_v_samp_factor, cinfo->image_width, component->width_in_blocks * 8);
}

extern "C" void h2v1_downsample(j_compress_ptr cinfo, jpeg_component_info *component,
                               JSAMPARRAY input, JSAMPARRAY output)
{
    int row;
    JDIMENSION column;
    JDIMENSION columns = component->width_in_blocks * 8;
    JSAMPROW src, dest;
    int bias;
    expand_right_edge(input, cinfo->max_v_samp_factor, cinfo->image_width, columns * 2);
    for (row = 0; row < component->v_samp_factor; ++row)
    {
        dest = output[row];
        src = input[row];
        bias = 0;
        for (column = 0; column < columns; ++column)
        {
            *dest++ = (src[0] + src[1] + bias) >> 1;
            bias ^= 1;
            src += 2;
        }
    }
}

extern "C" void h2v2_downsample(j_compress_ptr cinfo, jpeg_component_info *component,
                               JSAMPARRAY input, JSAMPARRAY output)
{
    int inputRow, row;
    JDIMENSION column;
    JDIMENSION columns = component->width_in_blocks * 8;
    JSAMPROW top, bottom, dest;
    int bias;
    expand_right_edge(input, cinfo->max_v_samp_factor, cinfo->image_width, columns * 2);
    inputRow = 0;
    for (row = 0; row < component->v_samp_factor; ++row)
    {
        dest = output[row];
        top = input[inputRow];
        bottom = input[inputRow + 1];
        bias = 1;
        for (column = 0; column < columns; ++column)
        {
            *dest++ = (top[0] + top[1] + bottom[0] + bottom[1] + bias) >> 2;
            bias ^= 3;
            top += 2;
            bottom += 2;
        }
        inputRow += 2;
    }
}

extern "C" void int_downsample(j_compress_ptr cinfo, jpeg_component_info *component,
                              JSAMPARRAY input, JSAMPARRAY output)
{
    int inputRow, row, horizontal, vertical, area, rounding, x, y;
    JDIMENSION column, inputColumn;
    JDIMENSION columns = component->width_in_blocks * 8;
    JSAMPROW src, dest;
    int sum;
    horizontal = cinfo->max_h_samp_factor / component->h_samp_factor;
    vertical = cinfo->max_v_samp_factor / component->v_samp_factor;
    area = horizontal * vertical;
    rounding = area / 2;

    expand_right_edge(input, cinfo->max_v_samp_factor, cinfo->image_width, columns * horizontal);
    inputRow = 0;
    for (row = 0; row < component->v_samp_factor; ++row)
    {
        dest = output[row];
        for (column = 0, inputColumn = 0; column < columns; ++column, inputColumn += horizontal)
        {
            sum = 0;
            for (y = 0; y < vertical; ++y)
            {
                src = input[inputRow + y] + inputColumn;
                for (x = 0; x < horizontal; ++x)
                    sum += *src++;
            }
            *dest++ = (sum + rounding) / area;
        }
        inputRow += vertical;
    }
}

extern "C" void jinit_downsampler(j_compress_ptr cinfo)
{
    enum
    {
        JPOOL_IMAGE = 1,
        JERR_CCIR601_NOTIMPL = 25,
        JERR_FRACT_SAMPLE_NOTIMPL = 38,
    };

    jpeg_component_downsampler *downsampler = static_cast<jpeg_component_downsampler *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_component_downsampler)));
    cinfo->downsample = &downsampler->pub;
    downsampler->pub.start_pass = start_pass_downsample;
    downsampler->pub.downsample = sep_downsample;
    downsampler->pub.need_context_rows = FALSE;

    if (cinfo->CCIR601_sampling)
    {
        cinfo->err->msg_code = JERR_CCIR601_NOTIMPL;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    int index;
    jpeg_component_info *component;
    for (index = 0, component = cinfo->comp_info; index < cinfo->num_components; ++index, ++component)
    {
        if (component->h_samp_factor == cinfo->max_h_samp_factor &&
            component->v_samp_factor == cinfo->max_v_samp_factor)
            downsampler->methods[index] = fullsize_downsample;
        else if (cinfo->max_h_samp_factor == component->h_samp_factor * 2 &&
                 component->v_samp_factor == cinfo->max_v_samp_factor)
            downsampler->methods[index] = h2v1_downsample;
        else if (cinfo->max_h_samp_factor == component->h_samp_factor * 2 &&
                 cinfo->max_v_samp_factor == component->v_samp_factor * 2)
            downsampler->methods[index] = h2v2_downsample;
        else if (cinfo->max_h_samp_factor % component->h_samp_factor == 0 &&
                 cinfo->max_v_samp_factor % component->v_samp_factor == 0)
            downsampler->methods[index] = int_downsample;
        else
        {
            cinfo->err->msg_code = JERR_FRACT_SAMPLE_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
    }
}
