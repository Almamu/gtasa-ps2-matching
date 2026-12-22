#include "jpeglib.h"

enum CompressPass
{
    MAIN_PASS,
    HUFF_OPT_PASS,
    OUTPUT_PASS,
};

struct jpeg_compress_master
{
    jpeg_comp_master pub;
    CompressPass pass_type;
    int pass_number;
    int total_passes;
    int scan_number;
};

extern "C" long long jdiv_round_up(long long, long long);

extern "C" void initial_compress_setup(j_compress_ptr cinfo)
{
    enum
    {
        JERR_BAD_PRECISION = 15, JERR_BAD_SAMPLING = 18, JERR_COMPONENT_COUNT = 26,
        JERR_EMPTY_IMAGE = 32, JERR_IMAGE_TOO_BIG = 41, JERR_WIDTH_OVERFLOW = 70,
        MAX_IMAGE_DIMENSION = 65500, MAX_COMPONENTS = 4, MAX_SAMP_FACTOR = 4,
        DCTSIZE = 8, BITS_IN_JSAMPLE = 8,
    };
    int ci;
    jpeg_component_info *component;
    long samples_per_row;
    JDIMENSION row_samples;
    if (cinfo->image_height == 0 || cinfo->image_width == 0 ||
        cinfo->num_components <= 0 || cinfo->input_components <= 0)
    {
        cinfo->err->msg_code = JERR_EMPTY_IMAGE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (static_cast<long>(cinfo->image_height) > MAX_IMAGE_DIMENSION ||
        static_cast<long>(cinfo->image_width) > MAX_IMAGE_DIMENSION)
    {
        cinfo->err->msg_code = JERR_IMAGE_TOO_BIG;
        cinfo->err->msg_parm.i[0] = MAX_IMAGE_DIMENSION;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    samples_per_row = static_cast<long>(cinfo->image_width) * cinfo->input_components;
    row_samples = static_cast<JDIMENSION>(samples_per_row);
    if (static_cast<long>(row_samples) != samples_per_row)
    {
        cinfo->err->msg_code = JERR_WIDTH_OVERFLOW;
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
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        component->component_index = ci;
        component->DCT_scaled_size = DCTSIZE;
        component->width_in_blocks = static_cast<JDIMENSION>(jdiv_round_up(
            static_cast<long>(cinfo->image_width) * component->h_samp_factor,
            cinfo->max_h_samp_factor * DCTSIZE));
        component->height_in_blocks = static_cast<JDIMENSION>(jdiv_round_up(
            static_cast<long>(cinfo->image_height) * component->v_samp_factor,
            cinfo->max_v_samp_factor * DCTSIZE));
        component->downsampled_width = static_cast<JDIMENSION>(jdiv_round_up(
            static_cast<long>(cinfo->image_width) * component->h_samp_factor, cinfo->max_h_samp_factor));
        component->downsampled_height = static_cast<JDIMENSION>(jdiv_round_up(
            static_cast<long>(cinfo->image_height) * component->v_samp_factor, cinfo->max_v_samp_factor));
        component->component_needed = TRUE;
    }
    cinfo->total_iMCU_rows = static_cast<JDIMENSION>(jdiv_round_up(cinfo->image_height, cinfo->max_v_samp_factor * DCTSIZE));
}

extern "C" void per_scan_setup(j_compress_ptr cinfo)
{
    enum { DCTSIZE = 8, MAX_COMPS_IN_SCAN = 4, MAX_BLOCKS_IN_MCU = 10,
           JERR_COMPONENT_COUNT = 26, JERR_BAD_MCU_SIZE = 13 };
    int ci;
    int blocks;
    jpeg_component_info *component;

    if (cinfo->comps_in_scan == 1)
    {
        component = cinfo->cur_comp_info[0];
        cinfo->MCUs_per_row = component->width_in_blocks;
        cinfo->MCU_rows_in_scan = component->height_in_blocks;
        component->MCU_width = 1;
        component->MCU_height = 1;
        component->MCU_blocks = 1;
        component->MCU_sample_width = DCTSIZE;
        component->last_col_width = 1;
        int remainder = component->height_in_blocks % component->v_samp_factor;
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
        cinfo->MCUs_per_row = static_cast<JDIMENSION>(jdiv_round_up(cinfo->image_width, cinfo->max_h_samp_factor * DCTSIZE));
        cinfo->MCU_rows_in_scan = static_cast<JDIMENSION>(jdiv_round_up(cinfo->image_height, cinfo->max_v_samp_factor * DCTSIZE));
        cinfo->blocks_in_MCU = 0;
        for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
        {
            component = cinfo->cur_comp_info[ci];
            component->MCU_width = component->h_samp_factor;
            component->MCU_height = component->v_samp_factor;
            component->MCU_blocks = component->MCU_width * component->MCU_height;
            component->MCU_sample_width = component->MCU_width * DCTSIZE;
            int remainder = component->width_in_blocks % component->MCU_width;
            if (remainder == 0)
                remainder = component->MCU_width;
            component->last_col_width = remainder;
            remainder = component->height_in_blocks % component->MCU_height;
            if (remainder == 0)
                remainder = component->MCU_height;
            component->last_row_height = remainder;

            blocks = component->MCU_blocks;
            if (cinfo->blocks_in_MCU + blocks > MAX_BLOCKS_IN_MCU)
            {
                cinfo->err->msg_code = JERR_BAD_MCU_SIZE;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            while (blocks-- > 0)
                cinfo->MCU_membership[cinfo->blocks_in_MCU++] = ci;
        }
    }

    if (cinfo->restart_in_rows > 0)
    {
        long interval = static_cast<long>(cinfo->restart_in_rows) * cinfo->MCUs_per_row;
        cinfo->restart_interval = static_cast<unsigned int>(interval < 65535L ? interval : 65535L);
    }
}

inline void select_scan_parameters(j_compress_ptr cinfo)
{
    enum { MAX_COMPS_IN_SCAN = 4, JERR_COMPONENT_COUNT = 26 };
    if (cinfo->num_components > MAX_COMPS_IN_SCAN)
    {
        cinfo->err->msg_code = JERR_COMPONENT_COUNT;
        cinfo->err->msg_parm.i[0] = cinfo->num_components;
        cinfo->err->msg_parm.i[1] = MAX_COMPS_IN_SCAN;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->comps_in_scan = cinfo->num_components;
    for (int ci = 0; ci < cinfo->num_components; ++ci)
        cinfo->cur_comp_info[ci] = &cinfo->comp_info[ci];
    cinfo->Ss = 0;
    cinfo->Se = 63;
    cinfo->Ah = 0;
    cinfo->Al = 0;
}

extern "C" void prepare_for_pass(j_compress_ptr cinfo)
{
    enum { JERR_NOT_COMPILED = 48 };
    jpeg_compress_master *master = reinterpret_cast<jpeg_compress_master *>(cinfo->master);
    switch (master->pass_type)
    {
    case MAIN_PASS:
        select_scan_parameters(cinfo);
        per_scan_setup(cinfo);
        if (!cinfo->raw_data_in)
        {
            cinfo->cconvert->start_pass(cinfo);
            cinfo->downsample->start_pass(cinfo);
            cinfo->prep->start_pass(cinfo, JBUF_PASS_THRU);
        }
        cinfo->fdct->start_pass(cinfo);
        cinfo->entropy->start_pass(cinfo, cinfo->optimize_coding);
        cinfo->coef->start_pass(cinfo, master->total_passes > 1 ? JBUF_SAVE_AND_PASS : JBUF_PASS_THRU);
        cinfo->main->start_pass(cinfo, JBUF_PASS_THRU);
        if (cinfo->optimize_coding)
            master->pub.call_pass_startup = FALSE;
        else
            master->pub.call_pass_startup = TRUE;
        break;

    case HUFF_OPT_PASS:
        select_scan_parameters(cinfo);
        per_scan_setup(cinfo);
        if (cinfo->Ss != 0 || cinfo->Ah == 0 || cinfo->arith_code)
        {
            cinfo->entropy->start_pass(cinfo, TRUE);
            cinfo->coef->start_pass(cinfo, JBUF_CRANK_DEST);
            master->pub.call_pass_startup = FALSE;
            break;
        }
        master->pass_type = OUTPUT_PASS;
        ++master->pass_number;
        // Fall through.

    case OUTPUT_PASS:
        if (!cinfo->optimize_coding)
        {
            select_scan_parameters(cinfo);
            per_scan_setup(cinfo);
        }
        cinfo->entropy->start_pass(cinfo, FALSE);
        cinfo->coef->start_pass(cinfo, JBUF_CRANK_DEST);
        if (master->scan_number == 0)
            cinfo->marker->write_frame_header(cinfo);
        cinfo->marker->write_scan_header(cinfo);
        master->pub.call_pass_startup = FALSE;
        break;

    default:
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
    master->pub.is_last_pass = master->pass_number == master->total_passes - 1;
    if (cinfo->progress != NULL)
    {
        cinfo->progress->completed_passes = master->pass_number;
        cinfo->progress->total_passes = master->total_passes;
    }
}

extern "C" void pass_startup(j_compress_ptr cinfo)
{
    cinfo->master->call_pass_startup = FALSE;
    cinfo->marker->write_frame_header(cinfo);
    cinfo->marker->write_scan_header(cinfo);
}

extern "C" void finish_pass_master(j_compress_ptr cinfo)
{
    jpeg_compress_master *master = reinterpret_cast<jpeg_compress_master *>(cinfo->master);
    cinfo->entropy->finish_pass(cinfo);
    switch (master->pass_type)
    {
    case MAIN_PASS:
        master->pass_type = OUTPUT_PASS;
        if (!cinfo->optimize_coding)
            ++master->scan_number;
        break;
    case HUFF_OPT_PASS:
        master->pass_type = OUTPUT_PASS;
        break;
    case OUTPUT_PASS:
        if (cinfo->optimize_coding)
            master->pass_type = HUFF_OPT_PASS;
        ++master->scan_number;
        break;
    }
    ++master->pass_number;
}

extern "C" void prepare_for_pass(j_compress_ptr);

extern "C" void initial_compress_setup(j_compress_ptr);

extern "C" void jinit_c_master_control(j_compress_ptr cinfo, boolean transcode_only)
{
    enum { JPOOL_IMAGE = 1, JERR_NOT_COMPILED = 48 };
    jpeg_compress_master *master = static_cast<jpeg_compress_master *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_compress_master)));
    cinfo->master = &master->pub;
    master->pub.prepare_for_pass = prepare_for_pass;
    master->pub.pass_startup = pass_startup;
    master->pub.finish_pass = finish_pass_master;
    master->pub.is_last_pass = FALSE;
    initial_compress_setup(cinfo);

    if (cinfo->scan_info != NULL)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
    {
        cinfo->progressive_mode = FALSE;
        cinfo->num_scans = 1;
    }
    if (cinfo->progressive_mode)
        cinfo->optimize_coding = TRUE;

    if (transcode_only)
    {
        if (cinfo->optimize_coding)
            master->pass_type = HUFF_OPT_PASS;
        else
            master->pass_type = OUTPUT_PASS;
    }
    else
        master->pass_type = MAIN_PASS;
    master->scan_number = 0;
    master->pass_number = 0;
    if (cinfo->optimize_coding)
        master->total_passes = cinfo->num_scans * 2;
    else
        master->total_passes = cinfo->num_scans;
}
