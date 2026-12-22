#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_BUFFER_MODE = 4, MAX_BLOCKS_IN_MCU = 10 };

struct jpeg_compress_coef_controller
{
    jpeg_c_coef_controller pub;
    JDIMENSION iMCU_row_num;
    JDIMENSION mcu_ctr;
    int MCU_vert_offset;
    int MCU_rows_per_iMCU_row;
    JBLOCK *MCU_buffer[MAX_BLOCKS_IN_MCU];
    jvirt_barray_ptr whole_image[4];
};

extern "C" boolean compress_data(j_compress_ptr, JSAMPIMAGE);
extern "C" boolean compress_first_pass(j_compress_ptr, JSAMPIMAGE);
extern "C" boolean compress_output(j_compress_ptr, JSAMPIMAGE);
extern "C" long long jround_up(long long, long long);

inline void start_iMCU_row(j_compress_ptr cinfo)
{
    jpeg_compress_coef_controller *coef = reinterpret_cast<jpeg_compress_coef_controller *>(cinfo->coef);
    if (cinfo->comps_in_scan > 1)
        coef->MCU_rows_per_iMCU_row = 1;
    else if (coef->iMCU_row_num < cinfo->total_iMCU_rows - 1)
        coef->MCU_rows_per_iMCU_row = cinfo->cur_comp_info[0]->v_samp_factor;
    else
        coef->MCU_rows_per_iMCU_row = cinfo->cur_comp_info[0]->last_row_height;
    coef->mcu_ctr = 0;
    coef->MCU_vert_offset = 0;
}

extern "C" void start_pass_compress_coef(j_compress_ptr cinfo, J_BUF_MODE mode)
{
    jpeg_compress_coef_controller *coef = reinterpret_cast<jpeg_compress_coef_controller *>(cinfo->coef);
    coef->iMCU_row_num = 0;
    start_iMCU_row(cinfo);
    switch (mode)
    {
    case JBUF_PASS_THRU:
        if (coef->whole_image[0] != NULL)
        {
            cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        coef->pub.compress_data = compress_data;
        break;
    case JBUF_SAVE_AND_PASS:
        if (coef->whole_image[0] == NULL)
        {
            cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        coef->pub.compress_data = compress_first_pass;
        break;
    case JBUF_CRANK_DEST:
        if (coef->whole_image[0] == NULL)
        {
            cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        coef->pub.compress_data = compress_output;
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
}

extern "C" void jinit_c_coef_controller(j_compress_ptr cinfo, boolean need_full_buffer)
{
    jpeg_compress_coef_controller *coef;
    int ci;
    jpeg_component_info *component;

    coef = static_cast<jpeg_compress_coef_controller *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_compress_coef_controller)));
    cinfo->coef = &coef->pub;
    coef->pub.start_pass = start_pass_compress_coef;
    if (need_full_buffer)
    {
        for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
            coef->whole_image[ci] = cinfo->mem->request_virt_barray(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, FALSE,
                static_cast<JDIMENSION>(jround_up(component->width_in_blocks, component->h_samp_factor)),
                static_cast<JDIMENSION>(jround_up(component->height_in_blocks, component->v_samp_factor)),
                component->v_samp_factor);
    }
    else
    {
        JBLOCK *buffer = static_cast<JBLOCK *>(cinfo->mem->alloc_large(
            reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, MAX_BLOCKS_IN_MCU * sizeof(JBLOCK)));
        for (int i = 0; i < MAX_BLOCKS_IN_MCU; ++i)
            coef->MCU_buffer[i] = buffer + i;
        coef->whole_image[0] = NULL;
    }
}

extern "C" void jzero_far(void *, size_t);

extern "C" boolean compress_data(j_compress_ptr cinfo, JSAMPIMAGE input)
{
    enum { DCTSIZE = 8 };
    jpeg_compress_coef_controller *coef = reinterpret_cast<jpeg_compress_coef_controller *>(cinfo->coef);
    JDIMENSION mcu_col;
    JDIMENSION last_mcu_col = cinfo->MCUs_per_row - 1;
    JDIMENSION last_iMCU_row = cinfo->total_iMCU_rows - 1;
    int block, col, row, ci, yoffset, block_count;
    JDIMENSION sample_row, sample_col;
    jpeg_component_info *component;

    for (yoffset = coef->MCU_vert_offset; yoffset < coef->MCU_rows_per_iMCU_row; ++yoffset)
    {
        for (mcu_col = coef->mcu_ctr; mcu_col <= last_mcu_col; ++mcu_col)
        {
            block = 0;
            for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
            {
                component = cinfo->cur_comp_info[ci];
                block_count = mcu_col < last_mcu_col ? component->MCU_width : component->last_col_width;
                sample_col = mcu_col * component->MCU_sample_width;
                sample_row = yoffset * DCTSIZE;
                for (row = 0; row < component->MCU_height; ++row, sample_row += DCTSIZE)
                {
                    if (coef->iMCU_row_num < last_iMCU_row || yoffset + row < component->last_row_height)
                    {
                        cinfo->fdct->forward_DCT(cinfo, component, input[component->component_index],
                            coef->MCU_buffer[block], sample_row, sample_col, block_count);
                        if (block_count < component->MCU_width)
                        {
                            jzero_far(coef->MCU_buffer[block + block_count],
                                      (component->MCU_width - block_count) * sizeof(JBLOCK));
                            for (col = block_count; col < component->MCU_width; ++col)
                                (*coef->MCU_buffer[block + col])[0] = (*coef->MCU_buffer[block + col - 1])[0];
                        }
                    }
                    else
                    {
                        jzero_far(coef->MCU_buffer[block], component->MCU_width * sizeof(JBLOCK));
                        for (col = 0; col < component->MCU_width; ++col)
                            (*coef->MCU_buffer[block + col])[0] = (*coef->MCU_buffer[block - 1])[0];
                    }
                    block += component->MCU_width;
                }
            }
            if (!cinfo->entropy->encode_mcu(cinfo, coef->MCU_buffer))
            {
                coef->MCU_vert_offset = yoffset;
                coef->mcu_ctr = mcu_col;
                return FALSE;
            }
        }
        coef->mcu_ctr = 0;
    }
    ++coef->iMCU_row_num;
    start_iMCU_row(cinfo);
    return TRUE;
}

extern "C" boolean compress_first_pass(j_compress_ptr cinfo, JSAMPIMAGE input)
{
    enum { DCTSIZE = 8 };
    jpeg_compress_coef_controller *coef = reinterpret_cast<jpeg_compress_coef_controller *>(cinfo->coef);
    JDIMENSION last_iMCU_row = cinfo->total_iMCU_rows - 1;
    JDIMENSION blocks_across, mcus_across, mcu;
    int block, ci, h_samp_factor, row, rows, ndummy;
    short last_dc;
    jpeg_component_info *component;
    JBLOCKARRAY buffer;
    JBLOCK *current, *previous;

    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        buffer = cinfo->mem->access_virt_barray(reinterpret_cast<j_common_ptr>(cinfo), coef->whole_image[ci],
            coef->iMCU_row_num * component->v_samp_factor, component->v_samp_factor, TRUE);
        if (coef->iMCU_row_num < last_iMCU_row)
            rows = component->v_samp_factor;
        else
        {
            rows = component->height_in_blocks % component->v_samp_factor;
            if (rows == 0)
                rows = component->v_samp_factor;
        }
        blocks_across = component->width_in_blocks;
        h_samp_factor = component->h_samp_factor;
        ndummy = blocks_across % h_samp_factor;
        if (ndummy > 0)
            ndummy = h_samp_factor - ndummy;
        for (row = 0; row < rows; ++row)
        {
            current = buffer[row];
            cinfo->fdct->forward_DCT(cinfo, component, input[ci], current, row * DCTSIZE, 0, blocks_across);
            if (ndummy > 0)
            {
                current += blocks_across;
                jzero_far(current, ndummy * sizeof(JBLOCK));
                last_dc = current[-1][0];
                for (block = 0; block < ndummy; ++block)
                    current[block][0] = last_dc;
            }
        }
        if (coef->iMCU_row_num == last_iMCU_row)
        {
            blocks_across += ndummy;
            mcus_across = blocks_across / h_samp_factor;
            for (row = rows; row < component->v_samp_factor; ++row)
            {
                current = buffer[row];
                previous = buffer[row - 1];
                jzero_far(current, blocks_across * sizeof(JBLOCK));
                for (mcu = 0; mcu < mcus_across; ++mcu)
                {
                    last_dc = previous[h_samp_factor - 1][0];
                    for (block = 0; block < h_samp_factor; ++block)
                        current[block][0] = last_dc;
                    current += h_samp_factor;
                    previous += h_samp_factor;
                }
            }
        }
    }
    return compress_output(cinfo, input);
}

extern "C" boolean compress_output(j_compress_ptr cinfo, JSAMPIMAGE)
{
    jpeg_compress_coef_controller *coef = reinterpret_cast<jpeg_compress_coef_controller *>(cinfo->coef);
    JDIMENSION mcu_col;
    int block, ci, x, y, yoffset;
    JDIMENSION start_col;
    JBLOCKARRAY buffers[4];
    JBLOCK *buffer;
    jpeg_component_info *component;

    for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
    {
        component = cinfo->cur_comp_info[ci];
        buffers[ci] = cinfo->mem->access_virt_barray(reinterpret_cast<j_common_ptr>(cinfo),
            coef->whole_image[component->component_index], coef->iMCU_row_num * component->v_samp_factor,
            component->v_samp_factor, FALSE);
    }
    for (yoffset = coef->MCU_vert_offset; yoffset < coef->MCU_rows_per_iMCU_row; ++yoffset)
    {
        for (mcu_col = coef->mcu_ctr; mcu_col < cinfo->MCUs_per_row; ++mcu_col)
        {
            block = 0;
            for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
            {
                component = cinfo->cur_comp_info[ci];
                start_col = mcu_col * component->MCU_width;
                for (y = 0; y < component->MCU_height; ++y)
                {
                    buffer = buffers[ci][y + yoffset] + start_col;
                    for (x = 0; x < component->MCU_width; ++x)
                        coef->MCU_buffer[block++] = buffer++;
                }
            }
            if (!cinfo->entropy->encode_mcu(cinfo, coef->MCU_buffer))
            {
                coef->MCU_vert_offset = yoffset;
                coef->mcu_ctr = mcu_col;
                return FALSE;
            }
        }
        coef->mcu_ctr = 0;
    }
    ++coef->iMCU_row_num;
    start_iMCU_row(cinfo);
    return TRUE;
}
