#include "jpeglib.h"

extern "C" void jinit_c_master_control(j_compress_ptr, boolean);
extern "C" void func_0088F1D0(j_compress_ptr);
extern "C" void jinit_downsampler(j_compress_ptr);
extern "C" void jinit_c_prep_controller(j_compress_ptr, boolean);
extern "C" void func_0088FE60(j_compress_ptr);
extern "C" void func_00891610(j_compress_ptr);
extern "C" void func_0088E770(j_compress_ptr, boolean);
extern "C" void jinit_c_main_controller(j_compress_ptr, boolean);
extern "C" void func_00894360(j_compress_ptr);

extern "C" void jinit_compress_master(j_compress_ptr cinfo)
{
    enum { JERR_ARITH_NOTIMPL = 1, JERR_NOT_COMPILED = 48 };
    jinit_c_master_control(cinfo, FALSE);
    if (!cinfo->raw_data_in)
    {
        func_0088F1D0(cinfo);
        jinit_downsampler(cinfo);
        jinit_c_prep_controller(cinfo, FALSE);
    }
    func_0088FE60(cinfo);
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
        func_00891610(cinfo);
    func_0088E770(cinfo, cinfo->num_scans > 1 || cinfo->optimize_coding);
    jinit_c_main_controller(cinfo, FALSE);
    func_00894360(cinfo);
    cinfo->mem->realize_virt_arrays(reinterpret_cast<j_common_ptr>(cinfo));
    cinfo->marker->write_file_header(cinfo);
}
