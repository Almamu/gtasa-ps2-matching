#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_BUFFER_MODE = 4, DCTSIZE = 8 };

struct jpeg_compress_main_controller
{
    jpeg_c_main_controller pub;
    JDIMENSION cur_iMCU_row;
    JDIMENSION rowgroup_ctr;
    boolean suspended;
    J_BUF_MODE pass_mode;
    JSAMPARRAY buffer[4];
};

extern "C" void process_data_simple_c_main(j_compress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);

extern "C" void start_pass_main(j_compress_ptr cinfo, J_BUF_MODE mode)
{
    jpeg_compress_main_controller *main = reinterpret_cast<jpeg_compress_main_controller *>(cinfo->main);
    if (cinfo->raw_data_in)
        return;
    main->cur_iMCU_row = 0;
    main->rowgroup_ctr = 0;
    main->suspended = FALSE;
    main->pass_mode = mode;
    switch (mode)
    {
    case JBUF_PASS_THRU:
        main->pub.process_data = process_data_simple_c_main;
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
}

extern "C" void process_data_simple_c_main(j_compress_ptr cinfo, JSAMPARRAY input, JDIMENSION *in_row_ctr,
                              JDIMENSION in_rows_avail)
{
    jpeg_compress_main_controller *main = reinterpret_cast<jpeg_compress_main_controller *>(cinfo->main);
    while (main->cur_iMCU_row < cinfo->total_iMCU_rows)
    {
        if (main->rowgroup_ctr < DCTSIZE)
            cinfo->prep->pre_process_data(cinfo, input, in_row_ctr, in_rows_avail, main->buffer,
                                          &main->rowgroup_ctr, DCTSIZE);
        if (main->rowgroup_ctr != DCTSIZE)
            return;
        if (!cinfo->coef->compress_data(cinfo, main->buffer))
        {
            if (!main->suspended)
            {
                --*in_row_ctr;
                main->suspended = TRUE;
            }
            return;
        }
        if (main->suspended)
        {
            ++*in_row_ctr;
            main->suspended = FALSE;
        }
        main->rowgroup_ctr = 0;
        ++main->cur_iMCU_row;
    }
}

extern "C" void jinit_c_main_controller(j_compress_ptr cinfo, boolean need_full_buffer)
{
    jpeg_compress_main_controller *main = static_cast<jpeg_compress_main_controller *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_compress_main_controller)));
    cinfo->main = &main->pub;
    main->pub.start_pass = start_pass_main;
    if (cinfo->raw_data_in)
        return;
    if (need_full_buffer)
    {
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    else
    {
        int ci;
        jpeg_component_info *component;
        for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
            main->buffer[ci] = cinfo->mem->alloc_sarray(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE,
                component->width_in_blocks * DCTSIZE, component->v_samp_factor * DCTSIZE);
    }
}
