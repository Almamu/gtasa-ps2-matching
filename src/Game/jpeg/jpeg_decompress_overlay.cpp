#include "jpeglib.h"

#include <string.h>

extern "C" void func_008A13B0(j_common_ptr cinfo);
extern "C" void func_00895160(j_common_ptr cinfo);
extern "C" void func_0089E120(j_decompress_ptr cinfo);
extern "C" void func_0089AC00(j_decompress_ptr cinfo);

void jpeg_CreateDecompress(j_decompress_ptr cinfo, int version, size_t structSize)
{
    enum
    {
        JERR_BAD_LIB_VERSION = 12,
        JERR_BAD_STRUCT_SIZE = 21,
        DSTATE_START = 200,
    };

    cinfo->mem = NULL;
    if (version != JPEG_LIB_VERSION)
    {
        cinfo->err->msg_code = JERR_BAD_LIB_VERSION;
        cinfo->err->msg_parm.i[0] = JPEG_LIB_VERSION;
        cinfo->err->msg_parm.i[1] = version;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (structSize != sizeof(*cinfo))
    {
        cinfo->err->msg_code = JERR_BAD_STRUCT_SIZE;
        cinfo->err->msg_parm.i[0] = (int)sizeof(*cinfo);
        cinfo->err->msg_parm.i[1] = (int)structSize;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    jpeg_error_mgr *error = cinfo->err;
    void *clientData = cinfo->client_data;
    memset(cinfo, 0, sizeof(*cinfo));
    cinfo->err = error;
    cinfo->client_data = clientData;
    cinfo->is_decompressor = TRUE;
    func_008A13B0(reinterpret_cast<j_common_ptr>(cinfo));

    cinfo->progress = NULL;
    cinfo->src = NULL;
    int i;
    for (i = 0; i < NUM_QUANT_TBLS; ++i)
        cinfo->quant_tbl_ptrs[i] = NULL;
    for (i = 0; i < NUM_HUFF_TBLS; ++i)
    {
        cinfo->dc_huff_tbl_ptrs[i] = NULL;
        cinfo->ac_huff_tbl_ptrs[i] = NULL;
    }
    cinfo->marker_list = NULL;
    func_0089E120(cinfo);
    func_0089AC00(cinfo);
    cinfo->global_state = DSTATE_START;
}

void jpeg_destroy_decompress(j_decompress_ptr cinfo)
{
    func_00895160(reinterpret_cast<j_common_ptr>(cinfo));
}

extern "C" void default_decompress_parms(j_decompress_ptr cinfo)
{
    enum
    {
        JWRN_ADOBE_XFORM = 114,
        JTRC_UNKNOWN_IDS = 111,
    };

    switch (cinfo->num_components)
    {
    case 1:
        cinfo->jpeg_color_space = JCS_GRAYSCALE;
        cinfo->out_color_space = JCS_GRAYSCALE;
        break;
    case 3:
        if (cinfo->saw_JFIF_marker)
            cinfo->jpeg_color_space = JCS_YCbCr;
        else if (cinfo->saw_Adobe_marker)
        {
            switch (cinfo->Adobe_transform)
            {
            case 0:
                cinfo->jpeg_color_space = JCS_RGB;
                break;
            case 1:
                cinfo->jpeg_color_space = JCS_YCbCr;
                break;
            default:
                cinfo->err->msg_code = JWRN_ADOBE_XFORM;
                cinfo->err->msg_parm.i[0] = cinfo->Adobe_transform;
                cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
                cinfo->jpeg_color_space = JCS_YCbCr;
                break;
            }
        }
        else
        {
            int id0 = cinfo->comp_info[0].component_id;
            int id1 = cinfo->comp_info[1].component_id;
            int id2 = cinfo->comp_info[2].component_id;
            if (id0 == 1 && id1 == 2 && id2 == 3)
                cinfo->jpeg_color_space = JCS_YCbCr;
            else if (id0 == 'R' && id1 == 'G' && id2 == 'B')
                cinfo->jpeg_color_space = JCS_RGB;
            else
            {
                int *ids = cinfo->err->msg_parm.i;
                ids[0] = id0;
                ids[1] = id1;
                ids[2] = id2;
                cinfo->err->msg_code = JTRC_UNKNOWN_IDS;
                cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
                cinfo->jpeg_color_space = JCS_YCbCr;
            }
        }
        cinfo->out_color_space = JCS_RGB;
        break;
    case 4:
        if (cinfo->saw_Adobe_marker)
        {
            switch (cinfo->Adobe_transform)
            {
            case 0:
                cinfo->jpeg_color_space = JCS_CMYK;
                break;
            case 2:
                cinfo->jpeg_color_space = JCS_YCCK;
                break;
            default:
                cinfo->err->msg_code = JWRN_ADOBE_XFORM;
                cinfo->err->msg_parm.i[0] = cinfo->Adobe_transform;
                cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
                cinfo->jpeg_color_space = JCS_YCCK;
                break;
            }
        }
        else
            cinfo->jpeg_color_space = JCS_CMYK;
        cinfo->out_color_space = JCS_CMYK;
        break;
    default:
        cinfo->jpeg_color_space = JCS_UNKNOWN;
        cinfo->out_color_space = JCS_UNKNOWN;
        break;
    }

    cinfo->scale_num = 1;
    cinfo->scale_denom = 1;
    cinfo->output_gamma = 1.0;
    cinfo->buffered_image = FALSE;
    cinfo->raw_data_out = FALSE;
    cinfo->dct_method = JDCT_ISLOW;
    cinfo->do_fancy_upsampling = TRUE;
    cinfo->do_block_smoothing = TRUE;
    cinfo->quantize_colors = FALSE;
    cinfo->dither_mode = JDITHER_FS;
    cinfo->two_pass_quantize = FALSE;
    cinfo->desired_number_of_colors = 256;
    cinfo->colormap = NULL;
    cinfo->enable_1pass_quant = FALSE;
    cinfo->enable_external_quant = FALSE;
    cinfo->enable_2pass_quant = FALSE;
}

enum
{
    DSTATE_START = 200,
    DSTATE_INHEADER = 201,
    DSTATE_READY = 202,
    DSTATE_PRELOAD = 203,
    DSTATE_PRESCAN = 204,
    DSTATE_SCANNING = 205,
    DSTATE_RAW_OK = 206,
    DSTATE_BUFIMAGE = 207,
    DSTATE_BUFPOST = 208,
    DSTATE_STOPPING = 210,
    JPEG_SUSPENDED = 0,
    JPEG_REACHED_SOS = 1,
    JPEG_REACHED_EOI = 2,
    JPEG_HEADER_TABLES_ONLY = 2,
    JERR_BAD_STATE = 20,
    JERR_NO_IMAGE = 51,
    JERR_TOO_LITTLE_DATA = 67,
};

struct jpeg_input_controller
{
    int (*consume_input)(j_decompress_ptr);
    void (*reset_input_controller)(j_decompress_ptr);
    void (*start_input_pass)(j_decompress_ptr);
    void (*finish_input_pass)(j_decompress_ptr);
    boolean has_multiple_scans;
    boolean eoi_reached;
};

struct jpeg_decomp_master
{
    void (*prepare_for_output_pass)(j_decompress_ptr);
    void (*finish_output_pass)(j_decompress_ptr);
    boolean is_dummy_pass;
};

extern "C" int jpeg_consume_input(j_decompress_ptr cinfo);
extern "C" void func_00895100(j_common_ptr cinfo);

int jpeg_read_header(j_decompress_ptr cinfo, boolean requireImage)
{
    if (cinfo->global_state != DSTATE_START && cinfo->global_state != DSTATE_INHEADER)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    int result = jpeg_consume_input(cinfo);
    switch (result)
    {
    case JPEG_REACHED_SOS:
        result = JPEG_HEADER_OK;
        break;
    case JPEG_REACHED_EOI:
        if (requireImage)
        {
            cinfo->err->msg_code = JERR_NO_IMAGE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        func_00895100(reinterpret_cast<j_common_ptr>(cinfo));
        result = JPEG_HEADER_TABLES_ONLY;
        break;
    case JPEG_SUSPENDED:
        break;
    }
    return result;
}

extern "C" int jpeg_consume_input(j_decompress_ptr cinfo)
{
    int result = JPEG_SUSPENDED;
    switch (cinfo->global_state)
    {
    case DSTATE_START:
        cinfo->inputctl->reset_input_controller(cinfo);
        cinfo->src->init_source(cinfo);
        cinfo->global_state = DSTATE_INHEADER;
        // Fall through and read the header during the first call.
    case DSTATE_INHEADER:
        result = cinfo->inputctl->consume_input(cinfo);
        if (result == JPEG_REACHED_SOS)
        {
            default_decompress_parms(cinfo);
            cinfo->global_state = DSTATE_READY;
        }
        break;
    case DSTATE_READY:
        result = JPEG_REACHED_SOS;
        break;
    case DSTATE_PRELOAD:
    case DSTATE_PRESCAN:
    case DSTATE_SCANNING:
    case DSTATE_RAW_OK:
    case DSTATE_BUFIMAGE:
    case DSTATE_BUFPOST:
    case DSTATE_STOPPING:
        result = cinfo->inputctl->consume_input(cinfo);
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
    return result;
}

boolean jpeg_finish_decompress(j_decompress_ptr cinfo)
{
    if ((cinfo->global_state == DSTATE_SCANNING || cinfo->global_state == DSTATE_RAW_OK) && !cinfo->buffered_image)
    {
        if (cinfo->output_scanline < cinfo->output_height)
        {
            cinfo->err->msg_code = JERR_TOO_LITTLE_DATA;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        cinfo->master->finish_output_pass(cinfo);
        cinfo->global_state = DSTATE_STOPPING;
    }
    else if (cinfo->global_state == DSTATE_BUFIMAGE)
        cinfo->global_state = DSTATE_STOPPING;
    else if (cinfo->global_state != DSTATE_STOPPING)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    while (!cinfo->inputctl->eoi_reached)
    {
        if (cinfo->inputctl->consume_input(cinfo) == JPEG_SUSPENDED)
            return FALSE;
    }
    cinfo->src->term_source(cinfo);
    func_00895100(reinterpret_cast<j_common_ptr>(cinfo));
    return TRUE;
}

struct jpeg_d_main_controller
{
    void (*start_pass)(j_decompress_ptr, int);
    void (*process_data)(j_decompress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);
};

extern "C" void func_0089E980(j_decompress_ptr cinfo);
extern "C" int output_pass_setup(j_decompress_ptr cinfo);

int jpeg_start_decompress(j_decompress_ptr cinfo)
{
    enum { JERR_NOT_COMPILED = 48 };

    if (cinfo->global_state == DSTATE_READY)
    {
        func_0089E980(cinfo);
        if (cinfo->buffered_image)
        {
            cinfo->global_state = DSTATE_BUFIMAGE;
            return TRUE;
        }
        cinfo->global_state = DSTATE_PRELOAD;
    }
    if (cinfo->global_state == DSTATE_PRELOAD)
    {
        if (cinfo->inputctl->has_multiple_scans)
        {
            cinfo->err->msg_code = JERR_NOT_COMPILED;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        cinfo->output_scan_number = cinfo->input_scan_number;
    }
    else if (cinfo->global_state != DSTATE_PRESCAN)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    return output_pass_setup(cinfo);
}

extern "C" int output_pass_setup(j_decompress_ptr cinfo)
{
    enum { JERR_NOT_COMPILED = 48 };

    if (cinfo->global_state != DSTATE_PRESCAN)
    {
        cinfo->master->prepare_for_output_pass(cinfo);
        cinfo->output_scanline = 0;
        cinfo->global_state = DSTATE_PRESCAN;
    }
    while (cinfo->master->is_dummy_pass)
    {
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->global_state = cinfo->raw_data_out ? DSTATE_RAW_OK : DSTATE_SCANNING;
    return TRUE;
}

JDIMENSION jpeg_read_scanlines(j_decompress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION maxLines)
{
    enum { JWRN_TOO_MUCH_DATA = 123 };

    if (cinfo->global_state != DSTATE_SCANNING)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->output_scanline >= cinfo->output_height)
    {
        cinfo->err->msg_code = JWRN_TOO_MUCH_DATA;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
        return 0;
    }
    if (cinfo->progress)
    {
        cinfo->progress->pass_counter = cinfo->output_scanline;
        cinfo->progress->pass_limit = cinfo->output_height;
        cinfo->progress->progress_monitor(reinterpret_cast<j_common_ptr>(cinfo));
    }

    JDIMENSION rows = 0;
    cinfo->main->process_data(cinfo, scanlines, &rows, maxLines);
    cinfo->output_scanline += rows;
    return rows;
}
