#include "jpeglib.h"

enum
{
    JCS_UNKNOWN = 0,
    JCS_GRAYSCALE = 1,
    JCS_YCbCr = 3,
    JCS_CMYK = 4,
    JCS_YCCK = 5,
    JERR_BAD_IN_COLORSPACE = 9,
};

extern "C" void func_00895960(j_compress_ptr cinfo, J_COLOR_SPACE colorSpace);

extern "C" void jpeg_default_colorspace(j_compress_ptr cinfo)
{
    switch (cinfo->in_color_space)
    {
    case JCS_GRAYSCALE:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_GRAYSCALE);
        break;
    case JCS_RGB:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_YCbCr);
        break;
    case JCS_YCbCr:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_YCbCr);
        break;
    case JCS_CMYK:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_CMYK);
        break;
    case JCS_YCCK:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_YCCK);
        break;
    case JCS_UNKNOWN:
        func_00895960(cinfo, (J_COLOR_SPACE)JCS_UNKNOWN);
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_IN_COLORSPACE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
}
