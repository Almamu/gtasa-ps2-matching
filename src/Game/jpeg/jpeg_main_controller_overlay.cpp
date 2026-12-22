#include "jpeglib.h"

struct jpeg_main_controller
{
    jpeg_d_main_controller pub;
    JSAMPARRAY buffer[4];
    boolean buffer_full;
    JDIMENSION rowgroup_ctr;
    JSAMPIMAGE xbuffer[2];
    int whichptr;
    int context_state;
    JDIMENSION rowgroups_avail;
    JDIMENSION iMCU_row_ctr;
};

enum { CTX_PREPARE_FOR_IMCU, CTX_PROCESS_IMCU, CTX_POSTPONED_ROW };
enum { JPOOL_IMAGE = 1, JERR_BAD_BUFFER_MODE = 4, JERR_NOTIMPL = 47 };

extern "C"
{
static void make_funny_pointers(j_decompress_ptr cinfo)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    int ci, i, rgroup;
    int groups = cinfo->min_DCT_scaled_size;
    jpeg_component_info *component;
    JSAMPARRAY buffer, first, second;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        rgroup = (component->v_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        first = main->xbuffer[0][ci];
        second = main->xbuffer[1][ci];
        buffer = main->buffer[ci];
        for (i = 0; i < rgroup * (groups + 2); ++i)
            first[i] = second[i] = buffer[i];
        for (i = 0; i < rgroup * 2; ++i)
        {
            second[rgroup * (groups - 2) + i] = buffer[rgroup * groups + i];
            second[rgroup * groups + i] = buffer[rgroup * (groups - 2) + i];
        }
        for (i = 0; i < rgroup; ++i)
            first[i - rgroup] = first[0];
    }
}
}

extern "C" void set_wraparound_pointers(j_decompress_ptr cinfo)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    int ci, i, rgroup;
    int groups = cinfo->min_DCT_scaled_size;
    jpeg_component_info *component;
    JSAMPARRAY first, second;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        rgroup = (component->v_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        first = main->xbuffer[0][ci];
        second = main->xbuffer[1][ci];
        for (i = 0; i < rgroup; ++i)
        {
            first[i - rgroup] = first[rgroup * (groups + 1) + i];
            second[i - rgroup] = second[rgroup * (groups + 1) + i];
            first[rgroup * (groups + 2) + i] = first[i];
            second[rgroup * (groups + 2) + i] = second[i];
        }
    }
}

extern "C" void set_bottom_pointers(j_decompress_ptr cinfo)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    int ci, i, rgroup, height, rows_left;
    jpeg_component_info *component;
    JSAMPARRAY buffer;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        height = component->v_samp_factor * component->DCT_scaled_size;
        rgroup = height / cinfo->min_DCT_scaled_size;
        rows_left = component->downsampled_height % static_cast<JDIMENSION>(height);
        if (rows_left == 0)
            rows_left = height;
        if (ci == 0)
            main->rowgroups_avail = (rows_left - 1) / rgroup + 1;
        buffer = main->xbuffer[main->whichptr][ci];
        for (i = 0; i < rgroup * 2; ++i)
            buffer[rows_left + i] = buffer[rows_left - 1];
    }
}

extern "C" void process_data_simple_main(j_decompress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);
extern "C" void process_data_context_main(j_decompress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);

// IJG's decompressor start_pass_main uses a separate name from the compressor callback (0x0089B590).
extern "C" void start_pass_d_main(j_decompress_ptr cinfo, int mode)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    switch (mode)
    {
    case JBUF_PASS_THRU:
        if (cinfo->upsample->need_context_rows)
        {
            main->pub.process_data = process_data_context_main;
            make_funny_pointers(cinfo);
            main->whichptr = 0;
            main->context_state = CTX_PREPARE_FOR_IMCU;
            main->iMCU_row_ctr = 0;
        }
        else
            main->pub.process_data = process_data_simple_main;
        main->buffer_full = FALSE;
        main->rowgroup_ctr = 0;
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
}

extern "C" void process_data_simple_main(j_decompress_ptr cinfo, JSAMPARRAY output, JDIMENSION *out_rows, JDIMENSION capacity)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    JDIMENSION rows;
    if (!main->buffer_full)
    {
        if (!cinfo->coef->decompress_data(cinfo, main->buffer))
            return;
        main->buffer_full = TRUE;
    }
    rows = cinfo->min_DCT_scaled_size;
    cinfo->post->post_process_data(cinfo, main->buffer, &main->rowgroup_ctr, rows, output, out_rows, capacity);
    if (main->rowgroup_ctr >= rows)
    {
        main->buffer_full = FALSE;
        main->rowgroup_ctr = 0;
    }
}

extern "C" void process_data_context_main(j_decompress_ptr cinfo, JSAMPARRAY output, JDIMENSION *out_rows, JDIMENSION capacity)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    if (!main->buffer_full)
    {
        if (!cinfo->coef->decompress_data(cinfo, main->xbuffer[main->whichptr]))
            return;
        main->buffer_full = TRUE;
        ++main->iMCU_row_ctr;
    }
    switch (main->context_state)
    {
    case CTX_POSTPONED_ROW:
        cinfo->post->post_process_data(cinfo, main->xbuffer[main->whichptr], &main->rowgroup_ctr,
                                  main->rowgroups_avail, output, out_rows, capacity);
        if (main->rowgroup_ctr < main->rowgroups_avail)
            return;
        main->context_state = CTX_PREPARE_FOR_IMCU;
        if (*out_rows >= capacity)
            return;
        // Fall through.
    case CTX_PREPARE_FOR_IMCU:
        main->rowgroup_ctr = 0;
        main->rowgroups_avail = cinfo->min_DCT_scaled_size - 1;
        if (main->iMCU_row_ctr == cinfo->total_iMCU_rows)
            set_bottom_pointers(cinfo);
        main->context_state = CTX_PROCESS_IMCU;
        // Fall through.
    case CTX_PROCESS_IMCU:
        cinfo->post->post_process_data(cinfo, main->xbuffer[main->whichptr], &main->rowgroup_ctr,
                                  main->rowgroups_avail, output, out_rows, capacity);
        if (main->rowgroup_ctr < main->rowgroups_avail)
            return;
        if (main->iMCU_row_ctr == 1)
            set_wraparound_pointers(cinfo);
        main->whichptr ^= 1;
        main->buffer_full = FALSE;
        main->rowgroup_ctr = cinfo->min_DCT_scaled_size + 1;
        main->rowgroups_avail = cinfo->min_DCT_scaled_size + 2;
        main->context_state = CTX_POSTPONED_ROW;
        break;
    }
}

inline void alloc_context_pointers(j_decompress_ptr cinfo)
{
    jpeg_main_controller *main = reinterpret_cast<jpeg_main_controller *>(cinfo->main);
    int ci, rgroup;
    int groups = cinfo->min_DCT_scaled_size;
    jpeg_component_info *component;
    JSAMPARRAY buffer;
    main->xbuffer[0] = static_cast<JSAMPIMAGE>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, 2 * cinfo->num_components * sizeof(JSAMPARRAY)));
    main->xbuffer[1] = main->xbuffer[0] + cinfo->num_components;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        rgroup = (component->v_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        buffer = static_cast<JSAMPARRAY>(cinfo->mem->alloc_small(
            reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, 2 * (rgroup * (groups + 4)) * sizeof(JSAMPROW)));
        buffer += rgroup;
        main->xbuffer[0][ci] = buffer;
        buffer += rgroup * (groups + 4);
        main->xbuffer[1][ci] = buffer;
    }
}

extern "C" void jinit_d_main_controller(j_decompress_ptr cinfo, boolean need_full_buffer)
{
    jpeg_main_controller *main;
    int ci, rgroup, groups;
    jpeg_component_info *component;
    main = static_cast<jpeg_main_controller *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_main_controller)));
    cinfo->main = &main->pub;
    main->pub.start_pass = start_pass_d_main;
    if (need_full_buffer)
    {
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->upsample->need_context_rows)
    {
        if (cinfo->min_DCT_scaled_size < 2)
        {
            cinfo->err->msg_code = JERR_NOTIMPL;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        alloc_context_pointers(cinfo);
        groups = cinfo->min_DCT_scaled_size + 2;
    }
    else
        groups = cinfo->min_DCT_scaled_size;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        rgroup = (component->v_samp_factor * component->DCT_scaled_size) / cinfo->min_DCT_scaled_size;
        main->buffer[ci] = cinfo->mem->alloc_sarray(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE,
                                                 component->width_in_blocks * component->DCT_scaled_size,
                                                 rgroup * groups);
    }
}
