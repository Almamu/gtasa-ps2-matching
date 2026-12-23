#include "jpeglib.h"

// the compressor's scanline entry points (libjpeg's jcapistd.c): the first of the library's files (0x0088DA00)

enum
{
    CSTATE_START = 100,
    CSTATE_SCANNING = 101,
    CSTATE_RAW_OK = 102,
    JERR_BAD_STATE = 20,
    JWRN_TOO_MUCH_DATA = 123,
};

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
