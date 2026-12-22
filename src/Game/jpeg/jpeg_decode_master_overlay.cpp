#include "jpeglib.h"

enum { DSTATE_READY = 202, JPOOL_IMAGE = 1, JERR_BAD_STATE = 20, JERR_WIDTH_OVERFLOW = 70,
       JERR_NOTIMPL = 47, JERR_NOT_COMPILED = 48, JERR_ARITH_NOTIMPL = 1,
       JERR_MODE_CHANGE = 46 };

struct jpeg_master
{
    jpeg_decomp_master pub;
    int pass_number;
    boolean using_merged_upsample;
    jpeg_color_quantizer *quantizer_1pass;
    jpeg_color_quantizer *quantizer_2pass;
};

extern "C" void *memset(void *, int, size_t);
extern "C" void *memcpy(void *, const void *, size_t);

extern "C" void jpeg_calc_output_dimensions(j_decompress_ptr cinfo)
{
    if (cinfo->global_state != DSTATE_READY)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->output_width = cinfo->image_width;
    cinfo->output_height = cinfo->image_height;
    switch (cinfo->out_color_space)
    {
    case JCS_GRAYSCALE:
        cinfo->out_color_components = 1;
        break;
    case JCS_RGB:
        cinfo->out_color_components = 4;
        break;
    case JCS_YCbCr:
        cinfo->out_color_components = 3;
        break;
    case JCS_CMYK:
    case JCS_YCCK:
        cinfo->out_color_components = 4;
        break;
    default:
        cinfo->out_color_components = cinfo->num_components;
        break;
    }
    cinfo->output_components = cinfo->quantize_colors ? 1 : cinfo->out_color_components;
    cinfo->rec_outbuf_height = 1;
}

extern "C" void prepare_range_limit_table(j_decompress_ptr cinfo)
{
    enum { MAX_SAMPLE = 255, CENTER_SAMPLE = 128 };
    JSAMPLE *table;
    int i;
    table = static_cast<JSAMPLE *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, 5 * (MAX_SAMPLE + 1) + CENTER_SAMPLE));
    table += MAX_SAMPLE + 1;
    cinfo->sample_range_limit = table;
    memset(table - (MAX_SAMPLE + 1), 0, MAX_SAMPLE + 1);
    for (i = 0; i <= MAX_SAMPLE; ++i)
        table[i] = static_cast<JSAMPLE>(i);
    table += CENTER_SAMPLE;
    for (i = CENTER_SAMPLE; i < 2 * (MAX_SAMPLE + 1); ++i)
        table[i] = MAX_SAMPLE;
    memset(table + 2 * (MAX_SAMPLE + 1), 0, 2 * (MAX_SAMPLE + 1) - CENTER_SAMPLE);
    memcpy(table + 4 * (MAX_SAMPLE + 1) - CENTER_SAMPLE, cinfo->sample_range_limit, CENTER_SAMPLE);
}

extern "C" void jinit_color_deconverter(j_decompress_ptr);
extern "C" void jinit_upsampler(j_decompress_ptr);
extern "C" void jinit_d_post_controller(j_decompress_ptr, boolean);
extern "C" void jinit_inverse_dct(j_decompress_ptr);
extern "C" void jinit_huff_decoder(j_decompress_ptr);
extern "C" void jinit_d_coef_controller(j_decompress_ptr, boolean);
extern "C" void jinit_d_main_controller(j_decompress_ptr, boolean);

extern "C" void master_selection(j_decompress_ptr cinfo)
{
    jpeg_master *master = reinterpret_cast<jpeg_master *>(cinfo->master);
    jpeg_calc_output_dimensions(cinfo);
    prepare_range_limit_table(cinfo);
    long samples_per_row = static_cast<long>(cinfo->output_width) * cinfo->out_color_components;
    if (static_cast<long>(static_cast<JDIMENSION>(samples_per_row)) != samples_per_row)
    {
        cinfo->err->msg_code = JERR_WIDTH_OVERFLOW;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    master->pass_number = 0;
    master->using_merged_upsample = FALSE;
    master->quantizer_1pass = NULL;
    master->quantizer_2pass = NULL;
    if (!cinfo->quantize_colors || !cinfo->buffered_image)
    {
        cinfo->enable_1pass_quant = FALSE;
        cinfo->enable_external_quant = FALSE;
        cinfo->enable_2pass_quant = FALSE;
    }
    if (cinfo->quantize_colors)
    {
        if (cinfo->raw_data_out)
        {
            cinfo->err->msg_code = JERR_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        if (cinfo->out_color_components != 3)
        {
            cinfo->enable_1pass_quant = TRUE;
            cinfo->enable_external_quant = FALSE;
            cinfo->enable_2pass_quant = FALSE;
            cinfo->colormap = NULL;
        }
        else if (cinfo->colormap != NULL)
            cinfo->enable_external_quant = TRUE;
        else if (cinfo->two_pass_quantize)
            cinfo->enable_2pass_quant = TRUE;
        else
            cinfo->enable_1pass_quant = TRUE;
        if (cinfo->enable_1pass_quant)
        {
            cinfo->err->msg_code = JERR_NOT_COMPILED;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        if (cinfo->enable_2pass_quant || cinfo->enable_external_quant)
        {
            cinfo->err->msg_code = JERR_NOT_COMPILED;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
    }

    if (!cinfo->raw_data_out)
    {
        if (master->using_merged_upsample)
        {
            cinfo->err->msg_code = JERR_NOT_COMPILED;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        else
        {
            jinit_color_deconverter(cinfo);
            jinit_upsampler(cinfo);
        }
        jinit_d_post_controller(cinfo, cinfo->enable_2pass_quant);
    }

    jinit_inverse_dct(cinfo);
    if (cinfo->arith_code)
    {
        cinfo->err->msg_code = JERR_ARITH_NOTIMPL;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else if (cinfo->progressive_mode)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
        jinit_huff_decoder(cinfo);
    jinit_d_coef_controller(cinfo, cinfo->inputctl->has_multiple_scans || cinfo->buffered_image);
    if (!cinfo->raw_data_out)
        jinit_d_main_controller(cinfo, FALSE);
    cinfo->mem->realize_virt_arrays(reinterpret_cast<j_common_ptr>(cinfo));
    cinfo->inputctl->start_input_pass(cinfo);
}

extern "C" void prepare_for_output_pass(j_decompress_ptr cinfo)
{
    jpeg_master *master = reinterpret_cast<jpeg_master *>(cinfo->master);
    if (master->pub.is_dummy_pass)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
    {
        if (cinfo->quantize_colors && cinfo->colormap == NULL)
        {
            if (cinfo->two_pass_quantize && cinfo->enable_2pass_quant)
            {
                cinfo->cquantize = master->quantizer_2pass;
                master->pub.is_dummy_pass = TRUE;
            }
            else if (cinfo->enable_1pass_quant)
                cinfo->cquantize = master->quantizer_1pass;
            else
            {
                cinfo->err->msg_code = JERR_MODE_CHANGE;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
        }
        cinfo->idct->start_pass(cinfo);
        cinfo->coef->start_output_pass(cinfo);
        if (!cinfo->raw_data_out)
        {
            if (!master->using_merged_upsample)
                cinfo->cconvert->start_pass(cinfo);
            cinfo->upsample->start_pass(cinfo);
            if (cinfo->quantize_colors)
                cinfo->cquantize->start_pass(cinfo, master->pub.is_dummy_pass);
            cinfo->post->start_pass(cinfo, master->pub.is_dummy_pass ? 3 : 0);
            cinfo->main->start_pass(cinfo, 0);
        }
    }
    if (cinfo->progress != NULL)
    {
        cinfo->progress->completed_passes = master->pass_number;
        cinfo->progress->total_passes = master->pass_number + (master->pub.is_dummy_pass ? 2 : 1);
        if (cinfo->buffered_image && !cinfo->inputctl->eoi_reached)
            cinfo->progress->total_passes += cinfo->enable_2pass_quant ? 2 : 1;
    }
}

extern "C" void finish_output_pass(j_decompress_ptr cinfo)
{
    jpeg_master *master = reinterpret_cast<jpeg_master *>(cinfo->master);
    if (cinfo->quantize_colors)
        cinfo->cquantize->finish_pass(cinfo);
    ++master->pass_number;
}

extern "C" void jinit_master_decompress(j_decompress_ptr cinfo)
{
    jpeg_master *master = static_cast<jpeg_master *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_master)));
    cinfo->master = &master->pub;
    master->pub.prepare_for_output_pass = prepare_for_output_pass;
    master->pub.finish_output_pass = finish_output_pass;
    master->pub.is_dummy_pass = FALSE;
    master_selection(cinfo);
}
