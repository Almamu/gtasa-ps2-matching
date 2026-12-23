#include "jpeglib.h"

enum
{
    D_MAX_BLOCKS_IN_MCU = 10,
    JPOOL_IMAGE = 1,
    JERR_NOT_COMPILED = 48,
    JPEG_SUSPENDED = 0,
    JPEG_ROW_COMPLETED = 3,
    JPEG_SCAN_COMPLETED = 4,
};

struct jpeg_coef_controller
{
    jpeg_d_coef_controller pub;
    JDIMENSION MCU_ctr;
    int MCU_vert_offset;
    int MCU_rows_per_iMCU_row;
    JBLOCK *MCU_buffer[D_MAX_BLOCKS_IN_MCU];
};

static inline void start_iMCU_row(j_decompress_ptr cinfo)
{
    jpeg_coef_controller *coef = reinterpret_cast<jpeg_coef_controller *>(cinfo->coef);
    if (cinfo->comps_in_scan > 1)
        coef->MCU_rows_per_iMCU_row = 1;
    else if (cinfo->input_iMCU_row < cinfo->total_iMCU_rows - 1)
        coef->MCU_rows_per_iMCU_row = cinfo->cur_comp_info[0]->v_samp_factor;
    else
        coef->MCU_rows_per_iMCU_row = cinfo->cur_comp_info[0]->last_row_height;
    coef->MCU_ctr = 0;
    coef->MCU_vert_offset = 0;
}

extern "C" void jpeg_coef_start_input_pass(j_decompress_ptr cinfo)
{
    cinfo->input_iMCU_row = 0;
    start_iMCU_row(cinfo);
}

extern "C" void jpeg_coef_start_output_pass(j_decompress_ptr cinfo)
{
    cinfo->output_iMCU_row = 0;
}

extern "C" void jzero_far(void *, size_t);

extern "C" int decompress_onepass(j_decompress_ptr cinfo, JSAMPIMAGE output)
{
    jpeg_coef_controller *coef = reinterpret_cast<jpeg_coef_controller *>(cinfo->coef);
    JDIMENSION mcuCol;
    JDIMENSION lastMcuCol = cinfo->MCUs_per_row - 1;
    JDIMENSION lastMcuRow = cinfo->total_iMCU_rows - 1;
    int block, componentIndex, x, y, rowOffset, usefulWidth;
    JSAMPARRAY dest;
    JDIMENSION startCol, outputCol;
    jpeg_component_info *component;
    InverseDct inverse;
    for (rowOffset = coef->MCU_vert_offset; rowOffset < coef->MCU_rows_per_iMCU_row; ++rowOffset)
    {
        for (mcuCol = coef->MCU_ctr; mcuCol <= lastMcuCol; ++mcuCol)
        {
            jzero_far(coef->MCU_buffer[0], cinfo->blocks_in_MCU * sizeof(JBLOCK));
            if (!cinfo->entropy->decode_mcu(cinfo, coef->MCU_buffer))
            {
                coef->MCU_vert_offset = rowOffset;
                coef->MCU_ctr = mcuCol;
                return JPEG_SUSPENDED;
            }

            block = 0;
            for (componentIndex = 0; componentIndex < cinfo->comps_in_scan; ++componentIndex)
            {
                component = cinfo->cur_comp_info[componentIndex];
                if (!component->component_needed)
                {
                    block += component->MCU_blocks;
                    continue;
                }

                inverse = cinfo->idct->inverse_DCT[component->component_index];
                usefulWidth = mcuCol < lastMcuCol ? component->MCU_width : component->last_col_width;
                dest = output[component->component_index] + rowOffset * component->DCT_scaled_size;
                startCol = mcuCol * component->MCU_sample_width;
                for (y = 0; y < component->MCU_height; ++y)
                {
                    if (cinfo->input_iMCU_row < lastMcuRow || rowOffset + y < component->last_row_height)
                    {
                        outputCol = startCol;
                        for (x = 0; x < usefulWidth; ++x)
                        {
                            inverse(cinfo, component, *coef->MCU_buffer[block + x], dest, outputCol);
                            outputCol += component->DCT_scaled_size;
                        }
                    }
                    block += component->MCU_width;
                    dest += component->DCT_scaled_size;
                }
            }
        }
        coef->MCU_ctr = 0;
    }

    ++cinfo->output_iMCU_row;
    if (++cinfo->input_iMCU_row < cinfo->total_iMCU_rows)
    {
        start_iMCU_row(cinfo);
        return JPEG_ROW_COMPLETED;
    }
    cinfo->inputctl->finish_input_pass(cinfo);
    return JPEG_SCAN_COMPLETED;
}

extern "C" int dummy_consume_data(j_decompress_ptr)
{
    return JPEG_SUSPENDED;
}

extern "C" int decompress_onepass(j_decompress_ptr cinfo, JSAMPIMAGE output);

extern "C" void jinit_d_coef_controller(j_decompress_ptr cinfo, boolean needFullBuffer)
{
    jpeg_coef_controller *coef = static_cast<jpeg_coef_controller *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_coef_controller)));
    cinfo->coef = &coef->pub;
    coef->pub.start_input_pass = jpeg_coef_start_input_pass;
    coef->pub.start_output_pass = jpeg_coef_start_output_pass;
    if (needFullBuffer)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
    {
        JBLOCK *buffer = static_cast<JBLOCK *>(
            cinfo->mem->alloc_large(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, D_MAX_BLOCKS_IN_MCU * sizeof(JBLOCK)));
        for (int i = 0; i < D_MAX_BLOCKS_IN_MCU; ++i)
            coef->MCU_buffer[i] = buffer + i;
        coef->pub.consume_data = dummy_consume_data;
        coef->pub.decompress_data = decompress_onepass;
        coef->pub.coef_arrays = NULL;
    }
}
