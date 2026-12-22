#include "jpeglib.h"

extern "C" void jinit_c_master_control(j_compress_ptr, boolean);
extern "C" void jinit_color_converter(j_compress_ptr);
extern "C" void jinit_downsampler(j_compress_ptr);
extern "C" void jinit_c_prep_controller(j_compress_ptr, boolean);
extern "C" void jinit_forward_dct(j_compress_ptr);
extern "C" void jinit_huff_encoder(j_compress_ptr);
extern "C" void jinit_c_coef_controller(j_compress_ptr, boolean);
extern "C" void jinit_c_main_controller(j_compress_ptr, boolean);
extern "C" void jinit_marker_writer(j_compress_ptr);

extern "C" void jinit_compress_master(j_compress_ptr cinfo)
{
    enum { JERR_ARITH_NOTIMPL = 1, JERR_NOT_COMPILED = 48 };
    jinit_c_master_control(cinfo, FALSE);
    if (!cinfo->raw_data_in)
    {
        jinit_color_converter(cinfo);
        jinit_downsampler(cinfo);
        jinit_c_prep_controller(cinfo, FALSE);
    }
    jinit_forward_dct(cinfo);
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
        jinit_huff_encoder(cinfo);
    jinit_c_coef_controller(cinfo, cinfo->num_scans > 1 || cinfo->optimize_coding);
    jinit_c_main_controller(cinfo, FALSE);
    jinit_marker_writer(cinfo);
    cinfo->mem->realize_virt_arrays(reinterpret_cast<j_common_ptr>(cinfo));
    cinfo->marker->write_file_header(cinfo);
}
