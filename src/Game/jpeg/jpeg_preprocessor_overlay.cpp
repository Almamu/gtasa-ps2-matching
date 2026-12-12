#include "jpeglib.h"

enum J_BUF_MODE
{
    JBUF_PASS_THRU,
    JBUF_SAVE_SOURCE,
    JBUF_CRANK_DEST,
    JBUF_SAVE_AND_PASS,
};

struct jpeg_c_prep_controller
{
    void (*start_pass)(j_compress_ptr, J_BUF_MODE);
    void (*pre_process_data)(j_compress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION, JSAMPIMAGE, JDIMENSION *, JDIMENSION);
};

struct jpeg_color_converter
{
    void (*start_pass)(j_compress_ptr);
    void (*color_convert)(j_compress_ptr, JSAMPARRAY, JSAMPIMAGE, JDIMENSION, int);
};

struct jpeg_prep_controller
{
    jpeg_c_prep_controller pub;
    JSAMPARRAY color_buf[4];
    JDIMENSION rows_to_go;
    int next_buf_row;
};

extern "C" void jcopy_sample_rows(JSAMPARRAY, int, JSAMPARRAY, int, int, JDIMENSION);

extern "C" void start_pass_prep(j_compress_ptr cinfo, J_BUF_MODE mode)
{
    enum { JERR_BAD_BUFFER_MODE = 4 };
    jpeg_prep_controller *prep = reinterpret_cast<jpeg_prep_controller *>(cinfo->prep);
    if (mode != JBUF_PASS_THRU)
    {
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    prep->rows_to_go = cinfo->image_height;
    prep->next_buf_row = 0;
}

static inline void expand_bottom_edge(JSAMPARRAY rows, JDIMENSION columns, int actual, int padded)
{
    for (int row = actual; row < padded; ++row)
        jcopy_sample_rows(rows, actual - 1, rows, row, 1, columns);
}

extern "C" void pre_process_data(j_compress_ptr cinfo, JSAMPARRAY input, JDIMENSION *inputRow, JDIMENSION inputRows,
                                 JSAMPIMAGE output, JDIMENSION *outputGroup, JDIMENSION outputGroups)
{
    jpeg_prep_controller *prep = reinterpret_cast<jpeg_prep_controller *>(cinfo->prep);
    int component;
    while (*inputRow < inputRows && *outputGroup < outputGroups)
    {
        const JDIMENSION available = inputRows - *inputRow;
        int rows = cinfo->max_v_samp_factor - prep->next_buf_row;
        rows = (JDIMENSION)rows < available ? rows : available;
        cinfo->cconvert->color_convert(cinfo, input + *inputRow, prep->color_buf, prep->next_buf_row, rows);
        *inputRow += rows;
        prep->next_buf_row += rows;
        prep->rows_to_go -= rows;

        if (prep->rows_to_go == 0 && prep->next_buf_row < cinfo->max_v_samp_factor)
        {
            for (component = 0; component < cinfo->num_components; ++component)
                expand_bottom_edge(prep->color_buf[component], cinfo->image_width, prep->next_buf_row, cinfo->max_v_samp_factor);
            prep->next_buf_row = cinfo->max_v_samp_factor;
        }

        if (prep->next_buf_row == cinfo->max_v_samp_factor)
        {
            cinfo->downsample->downsample(cinfo, prep->color_buf, 0, output, *outputGroup);
            prep->next_buf_row = 0;
            ++*outputGroup;
        }

        if (prep->rows_to_go == 0 && *outputGroup < outputGroups)
        {
            jpeg_component_info *info = cinfo->comp_info;
            for (component = 0; component < cinfo->num_components; ++component, ++info)
                expand_bottom_edge(output[component], info->width_in_blocks * 8,
                                   *outputGroup * info->v_samp_factor, outputGroups * info->v_samp_factor);
            *outputGroup = outputGroups;
            break;
        }
    }
}

extern "C" void jinit_c_prep_controller(j_compress_ptr cinfo, boolean needFullBuffer)
{
    enum
    {
        JERR_BAD_BUFFER_MODE = 4,
        JERR_NOT_COMPILED = 48,
        JPOOL_IMAGE = 1,
    };

    if (needFullBuffer)
    {
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    jpeg_prep_controller *prep = static_cast<jpeg_prep_controller *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_prep_controller)));
    cinfo->prep = &prep->pub;
    prep->pub.start_pass = start_pass_prep;
    if (cinfo->downsample->need_context_rows)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
    {
        prep->pub.pre_process_data = pre_process_data;
        int component;
        jpeg_component_info *info = cinfo->comp_info;
        for (component = 0; component < cinfo->num_components; ++component, ++info)
        {
            JDIMENSION width = (long long)cinfo->max_h_samp_factor * ((long long)info->width_in_blocks * 8) /
                               info->h_samp_factor;
            prep->color_buf[component] = cinfo->mem->alloc_sarray(reinterpret_cast<j_common_ptr>(cinfo),
                                                                 JPOOL_IMAGE, width, cinfo->max_v_samp_factor);
        }
    }
}
