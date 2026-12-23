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
    JPOOL_IMAGE = 1,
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

#define MARKER_WORD(value) \
    { \
        int low; \
        if (remaining == 0) \
        { \
            if (!src->fill_input_buffer(cinfo)) \
                return FALSE; \
            next = src->next_input_byte; \
            remaining = src->bytes_in_buffer; \
        } \
        --remaining; \
        (value) = *next++ << 8; \
        MARKER_BYTE(low); \
        (value) += low; \
    }

extern "C" boolean get_soi(j_decompress_ptr cinfo)
{
    enum { JERR_SOI_DUPLICATE = 61, JTRC_SOI = 102 };
    cinfo->err->msg_code = JTRC_SOI;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    if (cinfo->marker->saw_SOI)
    {
        cinfo->err->msg_code = JERR_SOI_DUPLICATE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    for (int i = 0; i < 16; ++i)
    {
        cinfo->arith_dc_L[i] = 0;
        cinfo->arith_dc_U[i] = 1;
        cinfo->arith_ac_K[i] = 5;
    }
    cinfo->restart_interval = 0;
    cinfo->jpeg_color_space = JCS_UNKNOWN;
    cinfo->CCIR601_sampling = FALSE;
    cinfo->saw_JFIF_marker = FALSE;
    cinfo->JFIF_major_version = 1;
    cinfo->JFIF_minor_version = 1;
    cinfo->density_unit = 0;
    cinfo->X_density = 1;
    cinfo->Y_density = 1;
    cinfo->saw_Adobe_marker = FALSE;
    cinfo->Adobe_transform = 0;
    cinfo->marker->saw_SOI = TRUE;
    return TRUE;
}

extern "C" boolean get_sof(j_decompress_ptr cinfo, boolean progressive, boolean arithmetic)
{
    enum { JERR_EMPTY_IMAGE = 32, JERR_BAD_LENGTH = 11, JERR_SOF_DUPLICATE = 58, JTRC_SOF = 100, JTRC_SOF_COMPONENT = 101 };
    int length, factors, i;
    jpeg_component_info *component;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    cinfo->progressive_mode = progressive;
    cinfo->arith_code = arithmetic;
    MARKER_WORD(length);
    MARKER_BYTE(cinfo->data_precision);
    MARKER_WORD(cinfo->image_height);
    MARKER_WORD(cinfo->image_width);
    MARKER_BYTE(cinfo->num_components);

    int *trace = cinfo->err->msg_parm.i;
    trace[0] = cinfo->unread_marker;
    trace[1] = cinfo->image_width;
    trace[2] = cinfo->image_height;
    trace[3] = cinfo->num_components;
    cinfo->err->msg_code = JTRC_SOF;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    if (cinfo->marker->saw_SOF)
    {
        cinfo->err->msg_code = JERR_SOF_DUPLICATE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->image_height == 0 || cinfo->image_width == 0 || cinfo->num_components <= 0)
    {
        cinfo->err->msg_code = JERR_EMPTY_IMAGE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (length - 8 != cinfo->num_components * 3)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (cinfo->comp_info == NULL)
        cinfo->comp_info = static_cast<jpeg_component_info *>(cinfo->mem->alloc_small(
            reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, cinfo->num_components * sizeof(jpeg_component_info)));
    component = cinfo->comp_info;
    for (i = 0; i < cinfo->num_components; ++i, ++component)
    {
        component->component_index = i;
        MARKER_BYTE(component->component_id);
        MARKER_BYTE(factors);
        component->h_samp_factor = (factors >> 4) & 15;
        component->v_samp_factor = factors & 15;
        MARKER_BYTE(component->quant_tbl_no);
        int *trace = cinfo->err->msg_parm.i;
        trace[0] = component->component_id;
        trace[1] = component->h_samp_factor;
        trace[2] = component->v_samp_factor;
        trace[3] = component->quant_tbl_no;
        cinfo->err->msg_code = JTRC_SOF_COMPONENT;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    }
    cinfo->marker->saw_SOF = TRUE;
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" boolean get_sos(j_decompress_ptr cinfo)
{
    enum
    {
        JERR_BAD_COMPONENT_ID = 5, JERR_BAD_LENGTH = 11, JERR_SOS_NO_SOF = 62,
        JTRC_SOS = 103, JTRC_SOS_COMPONENT = 104, JTRC_SOS_PARAMS = 105,
    };
    int length;
    int count, i, j, id, tables;
    jpeg_component_info *component;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    if (!cinfo->marker->saw_SOF)
    {
        cinfo->err->msg_code = JERR_SOS_NO_SOF;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    MARKER_WORD(length);
    MARKER_BYTE(count);
    cinfo->err->msg_code = JTRC_SOS;
    cinfo->err->msg_parm.i[0] = count;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    if (length != count * 2 + 6 || count < 1 || count > 4)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->comps_in_scan = count;
    for (i = 0; i < count; ++i)
    {
        MARKER_BYTE(id);
        MARKER_BYTE(tables);
        for (j = 0, component = cinfo->comp_info; j < cinfo->num_components; ++j, ++component)
            if (id == component->component_id)
                goto found_component;
        cinfo->err->msg_code = JERR_BAD_COMPONENT_ID;
        cinfo->err->msg_parm.i[0] = id;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));

    found_component:
        cinfo->cur_comp_info[i] = component;
        component->dc_tbl_no = (tables >> 4) & 15;
        component->ac_tbl_no = tables & 15;
        int *trace = cinfo->err->msg_parm.i;
        trace[0] = id;
        trace[1] = component->dc_tbl_no;
        trace[2] = component->ac_tbl_no;
        cinfo->err->msg_code = JTRC_SOS_COMPONENT;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    }
    MARKER_BYTE(cinfo->Ss);
    MARKER_BYTE(cinfo->Se);
    MARKER_BYTE(tables);
    cinfo->Ah = (tables >> 4) & 15;
    cinfo->Al = tables & 15;
    int *trace = cinfo->err->msg_parm.i;
    trace[0] = cinfo->Ss;
    trace[1] = cinfo->Se;
    trace[2] = cinfo->Ah;
    trace[3] = cinfo->Al;
    cinfo->err->msg_code = JTRC_SOS_PARAMS;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    cinfo->marker->next_restart_num = 0;
    ++cinfo->input_scan_number;
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" JHUFF_TBL *jpeg_alloc_huff_table(j_common_ptr);

extern "C" void *memcpy(void *, const void *, size_t);

extern "C" boolean get_dht(j_decompress_ptr cinfo)
{
    enum { JERR_BAD_HUFF_TABLE = 8, JERR_BAD_LENGTH = 11, JERR_DHT_INDEX = 30, JTRC_DHT = 80, JTRC_HUFFBITS = 86 };
    int length;
    int index, i, count;
    unsigned char bits[17];
    unsigned char huffval[256];
    JHUFF_TBL **table;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_WORD(length);
    length -= 2;
    while (length > 16)
    {
        MARKER_BYTE(index);
        cinfo->err->msg_code = JTRC_DHT;
        cinfo->err->msg_parm.i[0] = index;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        bits[0] = 0;
        count = 0;
        for (i = 1; i <= 16; ++i)
        {
            MARKER_BYTE(bits[i]);
            count += bits[i];
        }
        length -= 17;
        int *trace = cinfo->err->msg_parm.i;
        trace[0] = bits[1];
        trace[1] = bits[2];
        trace[2] = bits[3];
        trace[3] = bits[4];
        trace[4] = bits[5];
        trace[5] = bits[6];
        trace[6] = bits[7];
        trace[7] = bits[8];
        cinfo->err->msg_code = JTRC_HUFFBITS;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 2);
        trace = cinfo->err->msg_parm.i;
        trace[0] = bits[9];
        trace[1] = bits[10];
        trace[2] = bits[11];
        trace[3] = bits[12];
        trace[4] = bits[13];
        trace[5] = bits[14];
        trace[6] = bits[15];
        trace[7] = bits[16];
        cinfo->err->msg_code = JTRC_HUFFBITS;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 2);
        if (count > 256 || count > length)
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        for (i = 0; i < count; ++i)
            MARKER_BYTE(huffval[i]);
        length -= count;
        if (index & 0x10)
        {
            index -= 0x10;
            table = &cinfo->ac_huff_tbl_ptrs[index];
        }
        else
            table = &cinfo->dc_huff_tbl_ptrs[index];
        if (index < 0 || index >= NUM_HUFF_TBLS)
        {
            cinfo->err->msg_code = JERR_DHT_INDEX;
            cinfo->err->msg_parm.i[0] = index;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        if (*table == NULL)
            *table = jpeg_alloc_huff_table(reinterpret_cast<j_common_ptr>(cinfo));
        memcpy((*table)->bits, bits, sizeof(bits));
        memcpy((*table)->huffval, huffval, sizeof(huffval));
    }
    if (length != 0)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" JQUANT_TBL *jpeg_alloc_quant_table(j_common_ptr);

extern "C" const int jpeg_natural_order[];

extern "C" boolean get_dqt(j_decompress_ptr cinfo)
{
    enum { JERR_BAD_LENGTH = 11, JERR_DQT_INDEX = 31, JTRC_DQT = 81, JTRC_QUANTVALS = 93 };
    int length;
    int index, precision, i;
    unsigned int value;
    JQUANT_TBL *table;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_WORD(length);
    length -= 2;
    while (length > 0)
    {
        MARKER_BYTE(index);
        precision = index >> 4;
        index &= 15;
        cinfo->err->msg_code = JTRC_DQT;
        cinfo->err->msg_parm.i[0] = index;
        cinfo->err->msg_parm.i[1] = precision;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        if (index >= NUM_QUANT_TBLS)
        {
            cinfo->err->msg_code = JERR_DQT_INDEX;
            cinfo->err->msg_parm.i[0] = index;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        if (cinfo->quant_tbl_ptrs[index] == NULL)
            cinfo->quant_tbl_ptrs[index] = jpeg_alloc_quant_table(reinterpret_cast<j_common_ptr>(cinfo));
        table = cinfo->quant_tbl_ptrs[index];
        for (i = 0; i < 64; ++i)
        {
            if (precision)
                MARKER_WORD(value)
            else
                MARKER_BYTE(value);
            table->quantval[jpeg_natural_order[i]] = static_cast<unsigned short>(value);
        }
        if (cinfo->err->trace_level >= 2)
        {
            for (i = 0; i < 64; i += 8)
            {
                int *trace = cinfo->err->msg_parm.i;
                trace[0] = table->quantval[i];
                trace[1] = table->quantval[i + 1];
                trace[2] = table->quantval[i + 2];
                trace[3] = table->quantval[i + 3];
                trace[4] = table->quantval[i + 4];
                trace[5] = table->quantval[i + 5];
                trace[6] = table->quantval[i + 6];
                trace[7] = table->quantval[i + 7];
                cinfo->err->msg_code = JTRC_QUANTVALS;
                cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 2);
            }
        }
        length -= 65;
        if (precision)
            length -= 64;
    }
    if (length != 0)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" boolean get_dri(j_decompress_ptr cinfo)
{
    enum { JERR_BAD_LENGTH = 11, JTRC_DRI = 82 };
    int length;
    unsigned int interval;
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_WORD(length);
    if (length != 4)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    MARKER_WORD(interval);
    cinfo->err->msg_code = JTRC_DRI;
    cinfo->err->msg_parm.i[0] = interval;
    cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    cinfo->restart_interval = interval;
    SAVE_MARKER_SOURCE();
    return TRUE;
}

extern "C" void examine_app0(j_decompress_ptr cinfo, const JOCTET *data, unsigned int read_count, int remaining_length)
{
    enum
    {
        JTRC_APP0 = 77, JTRC_JFIF = 87, JTRC_JFIF_BADTHUMBNAILSIZE = 88,
        JTRC_JFIF_EXTENSION = 89, JTRC_JFIF_THUMBNAIL = 90, JTRC_THUMB_JPEG = 108,
        JTRC_THUMB_PALETTE = 109, JTRC_THUMB_RGB = 110, JWRN_JFIF_MAJOR = 119,
    };
    int total_length = read_count + remaining_length;
    if (read_count >= 14 &&
        data[0] == 'J' && data[1] == 'F' && data[2] == 'I' && data[3] == 'F' && data[4] == 0)
    {
        cinfo->saw_JFIF_marker = TRUE;
        cinfo->JFIF_major_version = data[5];
        cinfo->JFIF_minor_version = data[6];
        cinfo->density_unit = data[7];
        cinfo->X_density = (data[8] << 8) + data[9];
        cinfo->Y_density = (data[10] << 8) + data[11];
        if (cinfo->JFIF_major_version != 1)
        {
            cinfo->err->msg_code = JWRN_JFIF_MAJOR;
            cinfo->err->msg_parm.i[0] = cinfo->JFIF_major_version;
            cinfo->err->msg_parm.i[1] = cinfo->JFIF_minor_version;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
        }
        int *trace = cinfo->err->msg_parm.i;
        trace[0] = cinfo->JFIF_major_version;
        trace[1] = cinfo->JFIF_minor_version;
        trace[2] = cinfo->X_density;
        trace[3] = cinfo->Y_density;
        trace[4] = cinfo->density_unit;
        cinfo->err->msg_code = JTRC_JFIF;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        if (data[12] | data[13])
        {
            cinfo->err->msg_code = JTRC_JFIF_THUMBNAIL;
            cinfo->err->msg_parm.i[0] = data[12];
            cinfo->err->msg_parm.i[1] = data[13];
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        }
        total_length -= 14;
        if (total_length != (data[12] * data[13]) * 3)
        {
            cinfo->err->msg_code = JTRC_JFIF_BADTHUMBNAILSIZE;
            cinfo->err->msg_parm.i[0] = total_length;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        }
    }
    else if (read_count >= 6 &&
        data[0] == 'J' && data[1] == 'F' && data[2] == 'X' && data[3] == 'X' && data[4] == 0)
    {
        switch (data[5])
        {
        case 0x10:
            cinfo->err->msg_code = JTRC_THUMB_JPEG;
            cinfo->err->msg_parm.i[0] = total_length;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            break;
        case 0x11:
            cinfo->err->msg_code = JTRC_THUMB_PALETTE;
            cinfo->err->msg_parm.i[0] = total_length;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            break;
        case 0x13:
            cinfo->err->msg_code = JTRC_THUMB_RGB;
            cinfo->err->msg_parm.i[0] = total_length;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            break;
        default:
            cinfo->err->msg_code = JTRC_JFIF_EXTENSION;
            cinfo->err->msg_parm.i[0] = data[5];
            cinfo->err->msg_parm.i[1] = total_length;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
            break;
        }
    }
    else
    {
        cinfo->err->msg_code = JTRC_APP0;
        cinfo->err->msg_parm.i[0] = total_length;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    }
}

extern "C" void examine_app14(j_decompress_ptr cinfo, const JOCTET *data, unsigned int read_count, int remaining_length)
{
    enum { JTRC_ADOBE = 76, JTRC_APP14 = 78 };
    if (read_count >= 12 &&
        data[0] == 'A' && data[1] == 'd' && data[2] == 'o' && data[3] == 'b' && data[4] == 'e')
    {
        int version = (data[5] << 8) + data[6];
        int flags0 = (data[7] << 8) + data[8];
        int flags1 = (data[9] << 8) + data[10];
        int transform = data[11];
        int *trace = cinfo->err->msg_parm.i;
        trace[0] = version;
        trace[1] = flags0;
        trace[2] = flags1;
        trace[3] = transform;
        cinfo->err->msg_code = JTRC_ADOBE;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
        cinfo->saw_Adobe_marker = TRUE;
        cinfo->Adobe_transform = static_cast<unsigned char>(transform);
    }
    else
    {
        cinfo->err->msg_code = JTRC_APP14;
        cinfo->err->msg_parm.i[0] = read_count + remaining_length;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 1);
    }
}

extern "C" void examine_app0(j_decompress_ptr, const JOCTET *, unsigned int, int);

extern "C" void examine_app14(j_decompress_ptr, const JOCTET *, unsigned int, int);

extern "C" boolean get_interesting_appn(j_decompress_ptr cinfo)
{
    enum { JERR_UNKNOWN_MARKER = 68 };
    enum { APP_BUFFER_SIZE = 14 };
    int length;
    unsigned int i, read_count;
    JOCTET data[APP_BUFFER_SIZE];
    jpeg_source_mgr *src = cinfo->src;
    const JOCTET *next = src->next_input_byte;
    size_t remaining = src->bytes_in_buffer;
    MARKER_WORD(length);
    length -= 2;
    if (length >= APP_BUFFER_SIZE)
        read_count = APP_BUFFER_SIZE;
    else if (length > 0)
        read_count = static_cast<unsigned int>(length);
    else
        read_count = 0;
    for (i = 0; i < read_count; ++i)
        MARKER_BYTE(data[i]);
    length -= read_count;
    switch (cinfo->unread_marker)
    {
    case M_APP0:
        examine_app0(cinfo, data, read_count, length);
        break;
    case M_APP14:
        examine_app14(cinfo, data, read_count, length);
        break;
    default:
        cinfo->err->msg_code = JERR_UNKNOWN_MARKER;
        cinfo->err->msg_parm.i[0] = cinfo->unread_marker;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
    SAVE_MARKER_SOURCE();
    if (length > 0)
        cinfo->src->skip_input_data(cinfo, static_cast<long>(length));
    return TRUE;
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

extern "C" boolean get_soi(j_decompress_ptr);

extern "C" boolean get_sof(j_decompress_ptr, boolean, boolean);

extern "C" boolean get_sos(j_decompress_ptr);

extern "C" boolean get_dht(j_decompress_ptr);

extern "C" boolean get_dqt(j_decompress_ptr);

extern "C" boolean get_dri(j_decompress_ptr);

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
            if (!get_soi(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_SOF0:
        case M_SOF1:
            if (!get_sof(cinfo, FALSE, FALSE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF2:
            if (!get_sof(cinfo, TRUE, FALSE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF9:
            if (!get_sof(cinfo, FALSE, TRUE))
                return JPEG_SUSPENDED;
            break;
        case M_SOF10:
            if (!get_sof(cinfo, TRUE, TRUE))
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
            if (!get_sos(cinfo))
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
            if (!get_dht(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_DQT:
            if (!get_dqt(cinfo))
                return JPEG_SUSPENDED;
            break;
        case M_DRI:
            if (!get_dri(cinfo))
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

// inlined into jinit_marker_reader (0x0089E120)
#pragma auto_inline on
extern "C" void reset_marker_reader(j_decompress_ptr cinfo)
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
#pragma auto_inline reset

extern "C" int read_markers(j_decompress_ptr);
extern "C" boolean get_interesting_appn(j_decompress_ptr);

extern "C" void jinit_marker_reader(j_decompress_ptr cinfo)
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
    marker->process_APPn[0] = get_interesting_appn;
    marker->process_APPn[14] = get_interesting_appn;
    reset_marker_reader(cinfo);
}

#undef MARKER_WORD
#undef MARKER_BYTE
#undef SAVE_MARKER_SOURCE
