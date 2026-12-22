#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_LENGTH = 11, JERR_CANT_SUSPEND = 24, JTRC_16BIT_TABLES = 75,
       M_SOF0 = 0xC0, M_SOF1 = 0xC1, M_SOF2 = 0xC2, M_SOF9 = 0xC9,
       M_SOI = 0xD8, M_EOI = 0xD9, M_DRI = 0xDD };

struct jpeg_marker_writer_impl
{
    jpeg_marker_writer pub;
    void (*write_tables_only)(j_compress_ptr);
    void (*write_marker_header)(j_compress_ptr, int, unsigned int);
    void (*write_marker_byte)(j_compress_ptr, int);
    unsigned int last_restart_interval;
};

inline void emit_byte(j_compress_ptr cinfo, int value)
{
    jpeg_destination_mgr *dest = cinfo->dest;
    *dest->next_output_byte++ = static_cast<JOCTET>(value);
    if (--dest->free_in_buffer == 0)
        if (!dest->empty_output_buffer(cinfo))
        {
            cinfo->err->msg_code = JERR_CANT_SUSPEND;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
}

inline void emit_marker(j_compress_ptr cinfo, int marker)
{
    emit_byte(cinfo, 0xFF);
    emit_byte(cinfo, marker);
}

inline void emit_word(j_compress_ptr cinfo, int value)
{
    emit_byte(cinfo, value >> 8);
    emit_byte(cinfo, value);
}

extern "C" int emit_dqt(j_compress_ptr, int);
extern "C" void emit_dht(j_compress_ptr, int, boolean);
extern "C" void emit_sof(j_compress_ptr, int);
extern "C" void emit_sos(j_compress_ptr);
extern "C" void write_file_header(j_compress_ptr);

extern "C" void write_marker_header(j_compress_ptr cinfo, int marker, unsigned int datalen)
{
    if (datalen > 65533)
    {
        cinfo->err->msg_code = JERR_BAD_LENGTH;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    emit_marker(cinfo, marker);
    emit_word(cinfo, static_cast<int>(datalen + 2));
}

extern "C" void write_marker_byte(j_compress_ptr cinfo, int value)
{
    emit_byte(cinfo, value);
}

extern "C" void write_frame_header(j_compress_ptr cinfo)
{
    int ci, prec;
    boolean baseline;
    jpeg_component_info *component;

    prec = 0;
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
        prec += emit_dqt(cinfo, component->quant_tbl_no);
    if (cinfo->arith_code || cinfo->progressive_mode || cinfo->data_precision != 8)
        baseline = FALSE;
    else
    {
        baseline = TRUE;
        for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
            if (component->dc_tbl_no > 1 || component->ac_tbl_no > 1)
                baseline = FALSE;
        if (prec && baseline)
        {
            baseline = FALSE;
            cinfo->err->msg_code = JTRC_16BIT_TABLES;
            cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), 0);
        }
    }

    if (cinfo->arith_code)
        emit_sof(cinfo, M_SOF9);
    else if (cinfo->progressive_mode)
        emit_sof(cinfo, M_SOF2);
    else if (baseline)
        emit_sof(cinfo, M_SOF0);
    else
        emit_sof(cinfo, M_SOF1);
}

extern "C" void write_scan_header(j_compress_ptr cinfo)
{
    jpeg_marker_writer_impl *marker = reinterpret_cast<jpeg_marker_writer_impl *>(cinfo->marker);
    int ci;
    jpeg_component_info *component;

    if (!cinfo->arith_code)
    {
        for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
        {
            component = cinfo->cur_comp_info[ci];
            if (cinfo->progressive_mode)
            {
                if (cinfo->Ss == 0)
                {
                    if (cinfo->Ah == 0)
                        emit_dht(cinfo, component->dc_tbl_no, FALSE);
                }
                else
                    emit_dht(cinfo, component->ac_tbl_no, TRUE);
            }
            else
            {
                emit_dht(cinfo, component->dc_tbl_no, FALSE);
                emit_dht(cinfo, component->ac_tbl_no, TRUE);
            }
        }
    }
    if (cinfo->restart_interval != marker->last_restart_interval)
    {
        emit_marker(cinfo, M_DRI);
        emit_word(cinfo, 4);
        emit_word(cinfo, cinfo->restart_interval);
        marker->last_restart_interval = cinfo->restart_interval;
    }
    emit_sos(cinfo);
}

extern "C" void write_file_trailer(j_compress_ptr cinfo)
{
    emit_marker(cinfo, M_EOI);
}

extern "C" void write_tables_only(j_compress_ptr cinfo)
{
    int i;
    emit_marker(cinfo, M_SOI);
    for (i = 0; i < NUM_QUANT_TBLS; ++i)
        if (cinfo->quant_tbl_ptrs[i] != NULL)
            emit_dqt(cinfo, i);
    if (!cinfo->arith_code)
    {
        for (i = 0; i < NUM_HUFF_TBLS; ++i)
        {
            if (cinfo->dc_huff_tbl_ptrs[i] != NULL)
                emit_dht(cinfo, i, FALSE);
            if (cinfo->ac_huff_tbl_ptrs[i] != NULL)
                emit_dht(cinfo, i, TRUE);
        }
    }
    emit_marker(cinfo, M_EOI);
}

extern "C" void jinit_marker_writer(j_compress_ptr cinfo)
{
    jpeg_marker_writer_impl *marker = static_cast<jpeg_marker_writer_impl *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_marker_writer_impl)));
    cinfo->marker = &marker->pub;
    marker->pub.write_file_header = write_file_header;
    marker->pub.write_frame_header = write_frame_header;
    marker->pub.write_scan_header = write_scan_header;
    marker->pub.write_file_trailer = write_file_trailer;
    marker->write_tables_only = write_tables_only;
    marker->write_marker_header = write_marker_header;
    marker->write_marker_byte = write_marker_byte;
    marker->last_restart_interval = 0;
}

extern "C" const int jpeg_natural_order[80];

extern "C" int emit_dqt(j_compress_ptr cinfo, int table_index)
{
    enum { JERR_NO_QUANT_TABLE = 52, M_DQT = 0xDB, DCTSIZE2 = 64 };
    JQUANT_TBL *table = cinfo->quant_tbl_ptrs[table_index];
    int prec, i;
    if (table == NULL)
    {
        cinfo->err->msg_code = JERR_NO_QUANT_TABLE;
        cinfo->err->msg_parm.i[0] = table_index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    prec = 0;
    for (i = 0; i < DCTSIZE2; ++i)
        if (table->quantval[i] > 255)
            prec = 1;
    if (!table->sent_table)
    {
        emit_marker(cinfo, M_DQT);
        emit_word(cinfo, prec ? DCTSIZE2 * 2 + 3 : DCTSIZE2 + 3);
        emit_byte(cinfo, table_index + (prec << 4));
        for (i = 0; i < DCTSIZE2; ++i)
        {
            unsigned int value = table->quantval[jpeg_natural_order[i]];
            if (prec)
                emit_byte(cinfo, value >> 8);
            emit_byte(cinfo, value);
        }
        table->sent_table = TRUE;
    }
    return prec;
}

extern "C" void emit_dht(j_compress_ptr cinfo, int table_index, boolean is_ac)
{
    enum { JERR_NO_HUFF_TABLE = 50, M_DHT = 0xC4 };
    JHUFF_TBL *table;
    int i, count;
    if (is_ac)
    {
        table = cinfo->ac_huff_tbl_ptrs[table_index];
        table_index += 0x10;
    }
    else
        table = cinfo->dc_huff_tbl_ptrs[table_index];
    if (table == NULL)
    {
        cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
        cinfo->err->msg_parm.i[0] = table_index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (!table->sent_table)
    {
        emit_marker(cinfo, M_DHT);
        count = 0;
        for (i = 1; i <= 16; ++i)
            count += table->bits[i];
        emit_word(cinfo, count + 19);
        emit_byte(cinfo, table_index);
        for (i = 1; i <= 16; ++i)
            emit_byte(cinfo, table->bits[i]);
        for (i = 0; i < count; ++i)
            emit_byte(cinfo, table->huffval[i]);
        table->sent_table = TRUE;
    }
}

extern "C" void emit_sof(j_compress_ptr cinfo, int marker)
{
    enum { JERR_IMAGE_TOO_BIG = 41 };
    int ci;
    jpeg_component_info *component;

    emit_marker(cinfo, marker);
    emit_word(cinfo, 3 * cinfo->num_components + 8);
    if (static_cast<long>(cinfo->image_height) > 65535L || static_cast<long>(cinfo->image_width) > 65535L)
    {
        cinfo->err->msg_code = JERR_IMAGE_TOO_BIG;
        cinfo->err->msg_parm.i[0] = 65535;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    emit_byte(cinfo, cinfo->data_precision);
    emit_word(cinfo, cinfo->image_height);
    emit_word(cinfo, cinfo->image_width);
    emit_byte(cinfo, cinfo->num_components);
    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        emit_byte(cinfo, component->component_id);
        emit_byte(cinfo, (component->h_samp_factor << 4) + component->v_samp_factor);
        emit_byte(cinfo, component->quant_tbl_no);
    }
}

extern "C" void emit_sos(j_compress_ptr cinfo)
{
    enum { M_SOS = 0xDA };
    int i, dc, ac;
    jpeg_component_info *component;

    emit_marker(cinfo, M_SOS);
    emit_word(cinfo, cinfo->comps_in_scan * 2 + 6);
    emit_byte(cinfo, cinfo->comps_in_scan);
    for (i = 0; i < cinfo->comps_in_scan; ++i)
    {
        component = cinfo->cur_comp_info[i];
        emit_byte(cinfo, component->component_id);
        dc = component->dc_tbl_no;
        ac = component->ac_tbl_no;
        if (cinfo->progressive_mode)
        {
            if (cinfo->Ss == 0)
            {
                ac = 0;
                if (cinfo->Ah != 0 && !cinfo->arith_code)
                    dc = 0;
            }
            else
                dc = 0;
        }
        emit_byte(cinfo, (dc << 4) + ac);
    }
    emit_byte(cinfo, cinfo->Ss);
    emit_byte(cinfo, cinfo->Se);
    emit_byte(cinfo, (cinfo->Ah << 4) + cinfo->Al);
}

extern "C" void emit_adobe_app14(j_compress_ptr cinfo)
{
    enum { M_APP14 = 0xEE };
    emit_marker(cinfo, M_APP14);
    emit_word(cinfo, 14);
    emit_byte(cinfo, 'A');
    emit_byte(cinfo, 'd');
    emit_byte(cinfo, 'o');
    emit_byte(cinfo, 'b');
    emit_byte(cinfo, 'e');
    emit_word(cinfo, 100);
    emit_word(cinfo, 0);
    emit_word(cinfo, 0);
    switch (cinfo->jpeg_color_space)
    {
    case JCS_YCbCr:
        emit_byte(cinfo, 1);
        break;
    case JCS_YCCK:
        emit_byte(cinfo, 2);
        break;
    default:
        emit_byte(cinfo, 0);
        break;
    }
}

extern "C" void write_file_header(j_compress_ptr cinfo)
{
    jpeg_marker_writer_impl *marker = reinterpret_cast<jpeg_marker_writer_impl *>(cinfo->marker);
    emit_marker(cinfo, M_SOI);
    marker->last_restart_interval = 0;
    if (cinfo->write_JFIF_header)
    {
        enum { M_APP0 = 0xE0 };
        emit_marker(cinfo, M_APP0);
        emit_word(cinfo, 16);
        emit_byte(cinfo, 'J');
        emit_byte(cinfo, 'F');
        emit_byte(cinfo, 'I');
        emit_byte(cinfo, 'F');
        emit_byte(cinfo, 0);
        emit_byte(cinfo, cinfo->JFIF_major_version);
        emit_byte(cinfo, cinfo->JFIF_minor_version);
        emit_byte(cinfo, cinfo->density_unit);
        emit_word(cinfo, cinfo->X_density);
        emit_word(cinfo, cinfo->Y_density);
        emit_byte(cinfo, 0);
        emit_byte(cinfo, 0);
    }
    if (cinfo->write_Adobe_marker)
        emit_adobe_app14(cinfo);
}
