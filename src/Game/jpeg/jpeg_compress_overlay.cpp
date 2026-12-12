#include "jpeglib.h"
#include <string.h>

extern "C" void func_00895160(j_common_ptr cinfo);
extern "C" void func_008A13B0(j_common_ptr cinfo);

extern "C" void func_00895100(j_common_ptr cinfo);

enum
{
    CSTATE_START = 100,
    CSTATE_SCANNING = 101,
    CSTATE_RAW_OK = 102,
    CSTATE_WRCOEFS = 103,
    JERR_BAD_LIB_VERSION = 12,
    JERR_BAD_STATE = 20,
    JERR_BAD_STRUCT_SIZE = 21,
    JERR_CANT_SUSPEND = 24,
    JERR_TOO_LITTLE_DATA = 67,
    JWRN_TOO_MUCH_DATA = 123,
};

void jpeg_CreateCompress(j_compress_ptr cinfo, int version, size_t structsize)
{
    cinfo->mem = NULL;
    if (version != JPEG_LIB_VERSION)
    {
        cinfo->err->msg_code = JERR_BAD_LIB_VERSION;
        cinfo->err->msg_parm.i[0] = JPEG_LIB_VERSION;
        cinfo->err->msg_parm.i[1] = version;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (structsize != sizeof(jpeg_compress_struct))
    {
        cinfo->err->msg_code = JERR_BAD_STRUCT_SIZE;
        cinfo->err->msg_parm.i[0] = sizeof(jpeg_compress_struct);
        cinfo->err->msg_parm.i[1] = structsize;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    jpeg_error_mgr *err = cinfo->err;
    void *client_data = cinfo->client_data;
    memset(cinfo, 0, sizeof(jpeg_compress_struct));
    cinfo->err = err;
    cinfo->client_data = client_data;
    cinfo->is_decompressor = FALSE;
    func_008A13B0(reinterpret_cast<j_common_ptr>(cinfo));

    cinfo->progress = NULL;
    cinfo->dest = NULL;
    cinfo->comp_info = NULL;
    for (int i = 0; i < NUM_QUANT_TBLS; ++i)
        cinfo->quant_tbl_ptrs[i] = NULL;
    for (int i = 0; i < NUM_HUFF_TBLS; ++i)
    {
        cinfo->dc_huff_tbl_ptrs[i] = NULL;
        cinfo->ac_huff_tbl_ptrs[i] = NULL;
    }
    cinfo->script_space = NULL;
    cinfo->input_gamma = 1.0;
    cinfo->global_state = CSTATE_START;
}

void jpeg_destroy_compress(j_compress_ptr cinfo)
{
    func_00895160(reinterpret_cast<j_common_ptr>(cinfo));
}

void jpeg_suppress_tables(j_compress_ptr cinfo, boolean suppress)
{
    for (int i = 0; i < NUM_QUANT_TBLS; ++i)
    {
        if (cinfo->quant_tbl_ptrs[i])
            cinfo->quant_tbl_ptrs[i]->sent_table = suppress;
    }
    for (int i = 0; i < NUM_HUFF_TBLS; ++i)
    {
        if (cinfo->dc_huff_tbl_ptrs[i])
            cinfo->dc_huff_tbl_ptrs[i]->sent_table = suppress;
        if (cinfo->ac_huff_tbl_ptrs[i])
            cinfo->ac_huff_tbl_ptrs[i]->sent_table = suppress;
    }
}

void jpeg_finish_compress(j_compress_ptr cinfo)
{
    if (cinfo->global_state == CSTATE_SCANNING || cinfo->global_state == CSTATE_RAW_OK)
    {
        if (cinfo->next_scanline < cinfo->image_height)
        {
            cinfo->err->msg_code = JERR_TOO_LITTLE_DATA;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        cinfo->master->finish_pass(cinfo);
    }
    else if (cinfo->global_state != CSTATE_WRCOEFS)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    while (!cinfo->master->is_last_pass)
    {
        cinfo->master->prepare_for_pass(cinfo);
        for (JDIMENSION iMCU_row = 0; iMCU_row < cinfo->total_iMCU_rows; ++iMCU_row)
        {
            if (cinfo->progress)
            {
                cinfo->progress->pass_counter = iMCU_row;
                cinfo->progress->pass_limit = cinfo->total_iMCU_rows;
                cinfo->progress->progress_monitor(reinterpret_cast<j_common_ptr>(cinfo));
            }
            if (!cinfo->coef->compress_data(cinfo, NULL))
            {
                cinfo->err->msg_code = JERR_CANT_SUSPEND;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
        }
        cinfo->master->finish_pass(cinfo);
    }
    cinfo->marker->write_file_trailer(cinfo);
    cinfo->dest->term_destination(cinfo);
    func_00895100(reinterpret_cast<j_common_ptr>(cinfo));
}

extern "C" void jinit_compress_master(j_compress_ptr);

void jpeg_start_compress(j_compress_ptr cinfo, boolean write_all_tables)
{
    if (cinfo->global_state != CSTATE_START)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (write_all_tables)
        jpeg_suppress_tables(cinfo, FALSE);
    cinfo->err->reset_error_mgr(reinterpret_cast<j_common_ptr>(cinfo));
    cinfo->dest->init_destination(cinfo);
    jinit_compress_master(cinfo);
    cinfo->master->prepare_for_pass(cinfo);
    cinfo->next_scanline = 0;
    cinfo->global_state = cinfo->raw_data_in ? CSTATE_RAW_OK : CSTATE_SCANNING;
}

JDIMENSION jpeg_write_scanlines(j_compress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION num_lines)
{
    if (cinfo->global_state != CSTATE_SCANNING)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->next_scanline >= cinfo->image_height)
    {
        cinfo->err->msg_code = JWRN_TOO_MUCH_DATA;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
    }
    if (cinfo->progress != NULL)
    {
        cinfo->progress->pass_counter = cinfo->next_scanline;
        cinfo->progress->pass_limit = cinfo->image_height;
        cinfo->progress->progress_monitor(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->master->call_pass_startup)
        cinfo->master->pass_startup(cinfo);
    JDIMENSION rows_left = cinfo->image_height - cinfo->next_scanline;
    if (num_lines > rows_left)
        num_lines = rows_left;
    JDIMENSION consumed = 0;
    cinfo->main->process_data(cinfo, scanlines, &consumed, num_lines);
    cinfo->next_scanline += consumed;
    return consumed;
}
