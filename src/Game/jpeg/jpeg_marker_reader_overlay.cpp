#include "jpeglib.h"

enum
{
    M_TEM = 0x01,
    M_SOF0 = 0xC0,
    M_SOF1 = 0xC1,
    M_SOF2 = 0xC2,
    M_SOF3 = 0xC3,
    M_DHT = 0xC4,
    M_SOF5 = 0xC5,
    M_SOF6 = 0xC6,
    M_SOF7 = 0xC7,
    M_JPG = 0xC8,
    M_SOF9 = 0xC9,
    M_SOF10 = 0xCA,
    M_SOF11 = 0xCB,
    M_DAC = 0xCC,
    M_SOF13 = 0xCD,
    M_SOF14 = 0xCE,
    M_SOF15 = 0xCF,
    M_RST0 = 0xD0,
    M_RST1 = 0xD1,
    M_RST2 = 0xD2,
    M_RST3 = 0xD3,
    M_RST4 = 0xD4,
    M_RST5 = 0xD5,
    M_RST6 = 0xD6,
    M_RST7 = 0xD7,
    M_SOI = 0xD8,
    M_EOI = 0xD9,
    M_SOS = 0xDA,
    M_DQT = 0xDB,
    M_DNL = 0xDC,
    M_DRI = 0xDD,
    M_APP0 = 0xE0,
    M_APP1 = 0xE1,
    M_APP2 = 0xE2,
    M_APP3 = 0xE3,
    M_APP4 = 0xE4,
    M_APP5 = 0xE5,
    M_APP6 = 0xE6,
    M_APP7 = 0xE7,
    M_APP8 = 0xE8,
    M_APP9 = 0xE9,
    M_APP10 = 0xEA,
    M_APP11 = 0xEB,
    M_APP12 = 0xEC,
    M_APP13 = 0xED,
    M_APP14 = 0xEE,
    M_APP15 = 0xEF,
    M_COM = 0xFE,
    JPOOL_PERMANENT = 0,
    JTRC_MISC_MARKER = 91,
    JTRC_RECOVERY_ACTION = 97,
    JTRC_RST = 98,
    JWRN_EXTRANEOUS_DATA = 116,
    JWRN_MUST_RESYNC = 121,
};

typedef boolean (*MarkerHandler)(j_decompress_ptr);

struct jpeg_marker_reader_impl
{
    jpeg_marker_reader pub;
    MarkerHandler process_COM;
    MarkerHandler process_APPn[16];
    unsigned int length_limit_COM;
    unsigned int length_limit_APPn[16];
    jpeg_marker_struct *cur_marker;
    unsigned int bytes_read;
};

#define MARKER_BYTE(value) \
    { \
        if (remaining == 0) \
        { \
            if (!src->fill_input_buffer(cinfo)) \
                return FALSE; \
            next = src->next_input_byte; \
            remaining = src->bytes_in_buffer; \
        } \
        --remaining; \
        (value) = *next++; \
    }

#define SAVE_MARKER_SOURCE() \
    { \
        src->next_input_byte = next; \
        src->bytes_in_buffer = remaining; \
    }

extern "C" boolean skip_variable(j_decompress_ptr cinfo)
{
    int length, value;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_BYTE(value);
    length = value << 8;
    MARKER_BYTE(value);
    length += value;
    length -= 2;

    cinfo->err->msg_code = JTRC_MISC_MARKER;
    cinfo->err->msg_parm.i[0] = cinfo->unread_marker;
    cinfo->err->msg_parm.i[1] = length;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    SAVE_MARKER_SOURCE();
    if (length > 0)
        cinfo->src->skip_input_data(cinfo, (long)length);
    return TRUE;
}

extern "C" boolean next_marker(j_decompress_ptr cinfo)
{
    int c;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;

    for (;;)
    {
        MARKER_BYTE(c);
        while (c != 0xFF)
        {
            ++cinfo->marker->discarded_bytes;
            SAVE_MARKER_SOURCE();
            MARKER_BYTE(c);
        }
        do
        {
            MARKER_BYTE(c);
        } while (c == 0xFF);
        if (c != 0)
            break;

        cinfo->marker->discarded_bytes += 2;
        SAVE_MARKER_SOURCE();
    }

    if (cinfo->marker->discarded_bytes)
    {
        cinfo->err->msg_code = JWRN_EXTRANEOUS_DATA;
        cinfo->err->msg_parm.i[0] = cinfo->marker->discarded_bytes;
        cinfo->err->msg_parm.i[1] = c;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
        cinfo->marker->discarded_bytes = 0;
    }
    cinfo->unread_marker = c;
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" boolean first_marker(j_decompress_ptr cinfo)
{
    enum { JERR_NO_SOI = 53 };
    int first, second;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_BYTE(first);
    MARKER_BYTE(second);
    if (first != 0xFF || second != M_SOI)
    {
        cinfo->err->msg_code = JERR_NO_SOI;
        cinfo->err->msg_parm.i[0] = first;
        cinfo->err->msg_parm.i[1] = second;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->unread_marker = second;
    SAVE_MARKER_SOURCE();
    return TRUE;
}

#undef MARKER_BYTE
#undef SAVE_MARKER_SOURCE

extern "C" boolean read_restart_marker(j_decompress_ptr cinfo)
{
    if (cinfo->unread_marker == 0)
        if (!next_marker(cinfo))
            return FALSE;

    if (cinfo->unread_marker == M_RST0 + cinfo->marker->next_restart_num)
    {
        cinfo->err->msg_code = JTRC_RST;
        cinfo->err->msg_parm.i[0] = cinfo->marker->next_restart_num;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 3);
        cinfo->unread_marker = 0;
    }
    else
    {
        if (!cinfo->src->resync_to_restart(cinfo, cinfo->marker->next_restart_num))
            return FALSE;
    }
    cinfo->marker->next_restart_num = (cinfo->marker->next_restart_num + 1) & 7;
    return TRUE;
}

boolean jpeg_resync_to_restart(j_decompress_ptr cinfo, int desired)
{
    int marker = cinfo->unread_marker;
    int action;
    cinfo->err->msg_code = JWRN_MUST_RESYNC;
    cinfo->err->msg_parm.i[0] = marker;
    cinfo->err->msg_parm.i[1] = desired;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
    for (;;)
    {
        if (marker < M_SOF0)
            action = 2;
        else if (marker < M_RST0 || marker > M_RST7)
            action = 3;
        else
        {
            if (marker == M_RST0 + ((desired + 1) & 7) ||
                marker == M_RST0 + ((desired + 2) & 7))
                action = 3;
            else if (marker == M_RST0 + ((desired - 1) & 7) ||
                     marker == M_RST0 + ((desired - 2) & 7))
                action = 2;
            else
                action = 1;
        }

        cinfo->err->msg_code = JTRC_RECOVERY_ACTION;
        cinfo->err->msg_parm.i[0] = marker;
        cinfo->err->msg_parm.i[1] = action;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 4);
        switch (action)
        {
        case 1:
            cinfo->unread_marker = 0;
            return TRUE;
        case 2:
            if (!next_marker(cinfo))
                return FALSE;
            marker = cinfo->unread_marker;
            break;
        case 3:
            return TRUE;
        }
    }
}

extern "C" inline void reset_marker_reader(j_decompress_ptr cinfo)
{
    jpeg_marker_reader_impl *marker = reinterpret_cast<jpeg_marker_reader_impl *>(cinfo->marker);
    cinfo->comp_info = NULL;
    cinfo->input_scan_number = 0;
    cinfo->unread_marker = 0;
    marker->pub.saw_SOI = FALSE;
    marker->pub.saw_SOF = FALSE;
    marker->pub.discarded_bytes = 0;
    marker->cur_marker = NULL;
}

extern "C" int read_markers(j_decompress_ptr);
extern "C" boolean func_0089D380(j_decompress_ptr);

extern "C" void func_0089E120(j_decompress_ptr cinfo)
{
    jpeg_marker_reader_impl *marker = static_cast<jpeg_marker_reader_impl *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_PERMANENT, sizeof(jpeg_marker_reader_impl)));
    cinfo->marker = &marker->pub;

    marker->pub.reset_marker_reader = reset_marker_reader;
    marker->pub.read_markers = read_markers;
    marker->pub.read_restart_marker = read_restart_marker;
    marker->process_COM = skip_variable;
    marker->length_limit_COM = 0;
    for (int i = 0; i < 16; ++i)
    {
        marker->process_APPn[i] = skip_variable;
        marker->length_limit_APPn[i] = 0;
    }
    marker->process_APPn[0] = func_0089D380;
    marker->process_APPn[14] = func_0089D380;
    reset_marker_reader(cinfo);
}

extern "C" boolean func_0089BB30(j_decompress_ptr);
extern "C" boolean func_0089BC50(j_decompress_ptr, boolean, boolean);
extern "C" boolean func_0089C110(j_decompress_ptr);
extern "C" boolean func_0089C550(j_decompress_ptr);
extern "C" boolean func_0089C9A0(j_decompress_ptr);
extern "C" boolean func_0089CD40(j_decompress_ptr);

extern "C" int read_markers(j_decompress_ptr cinfo)
{
    enum
    {
        JPEG_SUSPENDED = 0,
        JPEG_REACHED_SOS = 1,
        JPEG_REACHED_EOI = 2,
        JERR_SOF_UNSUPPORTED = 60,
        JERR_UNKNOWN_MARKER = 68,
        JTRC_EOI = 85,
        JTRC_PARMLESS_MARKER = 92,
    };
    for (;;)
    {
        if (cinfo->unread_marker == 0)
        {
            if (!cinfo->marker->saw_SOI)
            {
                if (!first_marker(cinfo))
                    return JPEG_SUSPENDED;
            }
            else
            {
                if (!next_marker(cinfo))
                    return JPEG_SUSPENDED;
            }
        }

        switch (cinfo->unread_marker)
        {
        case M_SOI:
            if (!func_0089BB30(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_SOF0:
        case M_SOF1:
            if (!func_0089BC50(cinfo, FALSE, FALSE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF2:
            if (!func_0089BC50(cinfo, TRUE, FALSE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF9:
            if (!func_0089BC50(cinfo, FALSE, TRUE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF10:
            if (!func_0089BC50(cinfo, TRUE, TRUE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF3:
        case M_SOF5:
        case M_SOF6:
        case M_SOF7:
        case M_JPG:
        case M_SOF11:
        case M_SOF13:
        case M_SOF14:
        case M_SOF15:
            cinfo->err->msg_code = JERR_SOF_UNSUPPORTED;
            cinfo->err->msg_parm.i[0] = cinfo->unread_marker;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            break;
        case M_SOS:
            if (!func_0089C110(cinfo))
                return JPEG_SUSPENDED;
            cinfo->unread_marker = 0;
            return JPEG_REACHED_SOS;
        case M_EOI:
            cinfo->err->msg_code = JTRC_EOI;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            cinfo->unread_marker = 0;
            return JPEG_REACHED_EOI;
        case M_DAC:
            if (!skip_variable(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_DHT:
            if (!func_0089C550(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_DQT:
            if (!func_0089C9A0(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_DRI:
            if (!func_0089CD40(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_APP0:
        case M_APP1:
        case M_APP2:
        case M_APP3:
        case M_APP4:
        case M_APP5:
        case M_APP6:
        case M_APP7:
        case M_APP8:
        case M_APP9:
        case M_APP10:
        case M_APP11:
        case M_APP12:
        case M_APP13:
        case M_APP14:
        case M_APP15:
            if (!reinterpret_cast<jpeg_marker_reader_impl *>(cinfo->marker)->process_APPn[cinfo->unread_marker - M_APP0](cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_COM:
            if (!reinterpret_cast<jpeg_marker_reader_impl *>(cinfo->marker)->process_COM(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_RST0:
        case M_RST1:
        case M_RST2:
        case M_RST3:
        case M_RST4:
        case M_RST5:
        case M_RST6:
        case M_RST7:
        case M_TEM:
            cinfo->err->msg_code = JTRC_PARMLESS_MARKER;
            cinfo->err->msg_parm.i[0] = cinfo->unread_marker;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            break;
        case M_DNL:
            if (!skip_variable(cinfo))
                return JPEG_SUSPENDED;
            break;
        default:
            cinfo->err->msg_code = JERR_UNKNOWN_MARKER;
            cinfo->err->msg_parm.i[0] = cinfo->unread_marker;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            break;
        }
        cinfo->unread_marker = 0;
    }
}
