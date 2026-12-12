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

// libjpeg jpeg_set_colorspace. The overlay already references this symbol.
extern "C" void func_00895960(j_compress_ptr cinfo, J_COLOR_SPACE colorSpace)
{
    enum
    {
        CSTATE_START = 100,
        MAX_COMPONENTS = 4,
        JERR_BAD_J_COLORSPACE = 10,
        JERR_BAD_STATE = 20,
        JERR_COMPONENT_COUNT = 26,
    };

    jpeg_component_info *component;

#define SET_COMPONENT(index, id, horizontal, vertical, quant, dc, ac) \
    (component = &cinfo->comp_info[index], \
     component->component_id = (id), \
     component->h_samp_factor = (horizontal), \
     component->v_samp_factor = (vertical), \
     component->quant_tbl_no = (quant), \
     component->dc_tbl_no = (dc), \
     component->ac_tbl_no = (ac))

    if (cinfo->global_state != CSTATE_START)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->jpeg_color_space = colorSpace;
    cinfo->write_JFIF_header = FALSE;
    cinfo->write_Adobe_marker = FALSE;

    switch (colorSpace)
    {
    case JCS_GRAYSCALE:
        cinfo->write_JFIF_header = TRUE;
        cinfo->num_components = 1;
        SET_COMPONENT(0, 1, 1, 1, 0, 0, 0);
        break;
    case JCS_RGB:
        cinfo->write_Adobe_marker = TRUE;
        cinfo->num_components = 3;
        SET_COMPONENT(0, 'R', 1, 1, 0, 0, 0);
        SET_COMPONENT(1, 'G', 1, 1, 0, 0, 0);
        SET_COMPONENT(2, 'B', 1, 1, 0, 0, 0);
        break;
    case JCS_YCbCr:
        cinfo->write_JFIF_header = TRUE;
        cinfo->num_components = 3;
        SET_COMPONENT(0, 1, 2, 2, 0, 0, 0);
        SET_COMPONENT(1, 2, 1, 1, 1, 1, 1);
        SET_COMPONENT(2, 3, 1, 1, 1, 1, 1);
        break;
    case JCS_CMYK:
        cinfo->write_Adobe_marker = TRUE;
        cinfo->num_components = 4;
        SET_COMPONENT(0, 'C', 1, 1, 0, 0, 0);
        SET_COMPONENT(1, 'M', 1, 1, 0, 0, 0);
        SET_COMPONENT(2, 'Y', 1, 1, 0, 0, 0);
        SET_COMPONENT(3, 'K', 1, 1, 0, 0, 0);
        break;
    case JCS_YCCK:
        cinfo->write_Adobe_marker = TRUE;
        cinfo->num_components = 4;
        SET_COMPONENT(0, 1, 2, 2, 0, 0, 0);
        SET_COMPONENT(1, 2, 1, 1, 1, 1, 1);
        SET_COMPONENT(2, 3, 1, 1, 1, 1, 1);
        SET_COMPONENT(3, 4, 2, 2, 0, 0, 0);
        break;
    case JCS_UNKNOWN:
        cinfo->num_components = cinfo->input_components;
        if (cinfo->num_components < 1 || cinfo->num_components > MAX_COMPONENTS)
        {
            cinfo->err->msg_code = JERR_COMPONENT_COUNT;
            cinfo->err->msg_parm.i[0] = cinfo->num_components;
            cinfo->err->msg_parm.i[1] = MAX_COMPONENTS;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        for (int i = 0; i < cinfo->num_components; ++i)
            SET_COMPONENT(i, i, 1, 1, 0, 0, 0);
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_J_COLORSPACE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }

#undef SET_COMPONENT
}
