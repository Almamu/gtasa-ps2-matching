#include "jpeglib.h"

#include <string.h>

enum
{
    JPEG_SUSPENDED = 0,
    JPEG_REACHED_SOS = 1,
    JPEG_REACHED_EOI = 2,
    JERR_EOI_EXPECTED = 35,
    JERR_SOF_NO_SOS = 59,
    JPOOL_PERMANENT = 0,
};

struct jpeg_decoder_input_controller
{
    jpeg_input_controller pub;
    boolean inheaders;
};

extern "C" void jpeg_input_initial_setup(j_decompress_ptr);
extern "C" void jpeg_input_per_scan_setup(j_decompress_ptr);
extern "C" void latch_quant_tables(j_decompress_ptr);

extern "C" int consume_markers(j_decompress_ptr);

extern "C" long jdiv_round_up(long, long);

extern "C" void jpeg_input_initial_setup(j_decompress_ptr cinfo)
{
    enum
    {
        JPEG_MAX_DIMENSION = 65500,
        BITS_IN_JSAMPLE = 8,
        MAX_COMPONENTS = 4,
        MAX_SAMP_FACTOR = 4,
        DCTSIZE = 8,
        JERR_IMAGE_TOO_BIG = 41,
        JERR_BAD_PRECISION = 15,
        JERR_COMPONENT_COUNT = 26,
        JERR_BAD_SAMPLING = 18,
    };
    int ci;
    jpeg_component_info *component;

    if ((long)cinfo->image_height > (long)JPEG_MAX_DIMENSION ||
        (long)cinfo->image_width > (long)JPEG_MAX_DIMENSION)
    {
        cinfo->err->msg_code = JERR_IMAGE_TOO_BIG;
        cinfo->err->msg_parm.i[0] = JPEG_MAX_DIMENSION;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->data_precision != BITS_IN_JSAMPLE)
    {
        cinfo->err->msg_code = JERR_BAD_PRECISION;
        cinfo->err->msg_parm.i[0] = cinfo->data_precision;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->num_components > MAX_COMPONENTS)
    {
        cinfo->err->msg_code = JERR_COMPONENT_COUNT;
        cinfo->err->msg_parm.i[0] = cinfo->num_components;
        cinfo->err->msg_parm.i[1] = MAX_COMPONENTS;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    cinfo->max_h_samp_factor = 1;
    cinfo->max_v_samp_factor = 1;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        if (component->h_samp_factor <= 0 || component->h_samp_factor > MAX_SAMP_FACTOR ||
            component->v_samp_factor <= 0 || component->v_samp_factor > MAX_SAMP_FACTOR)
        {
            cinfo->err->msg_code = JERR_BAD_SAMPLING;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        cinfo->max_h_samp_factor = cinfo->max_h_samp_factor > component->h_samp_factor ?
                                  cinfo->max_h_samp_factor : component->h_samp_factor;
        cinfo->max_v_samp_factor = cinfo->max_v_samp_factor > component->v_samp_factor ?
                                  cinfo->max_v_samp_factor : component->v_samp_factor;
    }

    cinfo->min_DCT_scaled_size = DCTSIZE;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        component->DCT_scaled_size = DCTSIZE;
        component->width_in_blocks = (JDIMENSION)jdiv_round_up((long)cinfo->image_width * component->h_samp_factor,
                                                             cinfo->max_h_samp_factor * DCTSIZE);
        component->height_in_blocks = (JDIMENSION)jdiv_round_up((long)cinfo->image_height * component->v_samp_factor,
                                                              cinfo->max_v_samp_factor * DCTSIZE);
        component->downsampled_width = (JDIMENSION)jdiv_round_up((long)cinfo->image_width * component->h_samp_factor,
                                                               cinfo->max_h_samp_factor);
        component->downsampled_height = (JDIMENSION)jdiv_round_up((long)cinfo->image_height * component->v_samp_factor,
                                                                cinfo->max_v_samp_factor);
        component->component_needed = TRUE;
        component->quant_table = NULL;
    }

    cinfo->total_iMCU_rows = (JDIMENSION)jdiv_round_up((long)cinfo->image_height, cinfo->max_v_samp_factor * DCTSIZE);
    if (cinfo->comps_in_scan < cinfo->num_components || cinfo->progressive_mode)
        cinfo->inputctl->has_multiple_scans = TRUE;
    else
        cinfo->inputctl->has_multiple_scans = FALSE;
}

extern "C" void jpeg_input_per_scan_setup(j_decompress_ptr cinfo)
{
    enum
    {
        MAX_COMPS_IN_SCAN = 4,
        D_MAX_BLOCKS_IN_MCU = 10,
        DCTSIZE = 8,
        JERR_COMPONENT_COUNT = 26,
        JERR_BAD_MCU_SIZE = 13,
    };
    int ci, blocks, remainder;
    jpeg_component_info *component;

    if (cinfo->comps_in_scan == 1)
    {
        component = cinfo->cur_comp_info[0];
        cinfo->MCUs_per_row = component->width_in_blocks;
        cinfo->MCU_rows_in_scan = component->height_in_blocks;
        component->MCU_width = 1;
        component->MCU_height = 1;
        component->MCU_blocks = 1;
        component->MCU_sample_width = component->DCT_scaled_size;
        component->last_col_width = 1;
        remainder = (int)(component->height_in_blocks % component->v_samp_factor);
        if (remainder == 0)
            remainder = component->v_samp_factor;
        component->last_row_height = remainder;
        cinfo->blocks_in_MCU = 1;
        cinfo->MCU_membership[0] = 0;
    }
    else
    {
        if (cinfo->comps_in_scan <= 0 || cinfo->comps_in_scan > MAX_COMPS_IN_SCAN)
        {
            cinfo->err->msg_code = JERR_COMPONENT_COUNT;
            cinfo->err->msg_parm.i[0] = cinfo->comps_in_scan;
            cinfo->err->msg_parm.i[1] = MAX_COMPS_IN_SCAN;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        cinfo->MCUs_per_row = (JDIMENSION)jdiv_round_up((long)cinfo->image_width, cinfo->max_h_samp_factor * DCTSIZE);
        cinfo->MCU_rows_in_scan = (JDIMENSION)jdiv_round_up((long)cinfo->image_height, cinfo->max_v_samp_factor * DCTSIZE);
        cinfo->blocks_in_MCU = 0;
        for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
        {
            component = cinfo->cur_comp_info[ci];
            component->MCU_width = component->h_samp_factor;
            component->MCU_height = component->v_samp_factor;
            component->MCU_blocks = component->MCU_width * component->MCU_height;
            component->MCU_sample_width = component->MCU_width * component->DCT_scaled_size;
            remainder = (int)(component->width_in_blocks % component->MCU_width);
            if (remainder == 0)
                remainder = component->MCU_width;
            component->last_col_width = remainder;
            remainder = (int)(component->height_in_blocks % component->MCU_height);
            if (remainder == 0)
                remainder = component->MCU_height;
            component->last_row_height = remainder;
            blocks = component->MCU_blocks;
            if (cinfo->blocks_in_MCU + blocks > D_MAX_BLOCKS_IN_MCU)
            {
                cinfo->err->msg_code = JERR_BAD_MCU_SIZE;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            while (blocks-- > 0)
                cinfo->MCU_membership[cinfo->blocks_in_MCU++] = ci;
        }
    }
}

extern "C" void latch_quant_tables(j_decompress_ptr cinfo)
{
    enum { JERR_NO_QUANT_TABLE = 52, JPOOL_IMAGE = 1 };
    int ci, tableIndex;
    jpeg_component_info *component;
    JQUANT_TBL *table;

    for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
    {
        component = cinfo->cur_comp_info[ci];
        if (component->quant_table)
            continue;
        tableIndex = component->quant_tbl_no;
        if (tableIndex < 0 || tableIndex >= NUM_QUANT_TBLS || !cinfo->quant_tbl_ptrs[tableIndex])
        {
            cinfo->err->msg_code = JERR_NO_QUANT_TABLE;
            cinfo->err->msg_parm.i[0] = tableIndex;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        table = static_cast<JQUANT_TBL *>(cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(JQUANT_TBL)));
        memcpy(table, cinfo->quant_tbl_ptrs[tableIndex], sizeof(JQUANT_TBL));
        component->quant_table = table;
    }
}

// inlined into consume_markers, which comes after it (0x0089AA20 calls per_scan_setup and latch_quant_tables itself)
#pragma auto_inline on
extern "C" void jpeg_input_start_pass(j_decompress_ptr cinfo)
{
    jpeg_input_per_scan_setup(cinfo);
    latch_quant_tables(cinfo);
    cinfo->entropy->start_pass(cinfo);
    cinfo->coef->start_input_pass(cinfo);
    cinfo->inputctl->consume_input = cinfo->coef->consume_data;
}
#pragma auto_inline reset

extern "C" void jpeg_input_finish_pass(j_decompress_ptr cinfo)
{
    cinfo->inputctl->consume_input = consume_markers;
}

extern "C" int consume_markers(j_decompress_ptr cinfo)
{
    jpeg_decoder_input_controller *input = reinterpret_cast<jpeg_decoder_input_controller *>(cinfo->inputctl);
    if (input->pub.eoi_reached)
        return JPEG_REACHED_EOI;

    int result = cinfo->marker->read_markers(cinfo);
    switch (result)
    {
    case JPEG_REACHED_SOS:
        if (input->inheaders)
        {
            jpeg_input_initial_setup(cinfo);
            input->inheaders = FALSE;
        }
        else
        {
            if (!input->pub.has_multiple_scans)
            {
                cinfo->err->msg_code = JERR_EOI_EXPECTED;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            jpeg_input_start_pass(cinfo);
        }
        break;

    case JPEG_REACHED_EOI:
        input->pub.eoi_reached = TRUE;
        if (input->inheaders)
        {
            if (cinfo->marker->saw_SOF)
            {
                cinfo->err->msg_code = JERR_SOF_NO_SOS;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
        }
        else if (cinfo->output_scan_number > cinfo->input_scan_number)
            cinfo->output_scan_number = cinfo->input_scan_number;
        break;

    case JPEG_SUSPENDED:
        break;
    }
    return result;
}

extern "C" void reset_input_controller(j_decompress_ptr cinfo)
{
    jpeg_decoder_input_controller *input = reinterpret_cast<jpeg_decoder_input_controller *>(cinfo->inputctl);
    input->pub.consume_input = consume_markers;
    input->pub.has_multiple_scans = FALSE;
    input->pub.eoi_reached = FALSE;
    input->inheaders = TRUE;
    cinfo->err->reset_error_mgr(reinterpret_cast<j_common_ptr>(cinfo));
    cinfo->marker->reset_marker_reader(cinfo);
    cinfo->coef_bits = NULL;
}

extern "C" void jinit_input_controller(j_decompress_ptr cinfo)
{
    jpeg_decoder_input_controller *input = static_cast<jpeg_decoder_input_controller *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_PERMANENT, sizeof(jpeg_decoder_input_controller)));
    cinfo->inputctl = &input->pub;
    input->pub.consume_input = consume_markers;
    input->pub.reset_input_controller = reset_input_controller;
    input->pub.start_input_pass = jpeg_input_start_pass;
    input->pub.finish_input_pass = jpeg_input_finish_pass;
    input->pub.has_multiple_scans = FALSE;
    input->pub.eoi_reached = FALSE;
    input->inheaders = TRUE;
}
