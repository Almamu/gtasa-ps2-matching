#include "jpeglib.h"

#include <string.h>

enum
{
    D_MAX_BLOCKS_IN_MCU = 10,
    JPOOL_IMAGE = 1,
    JWRN_NOT_SEQUENTIAL = 122,
};

struct jpeg_huffman_derived_table;

struct jpeg_bitread_state
{
    unsigned int get_buffer;
    int bits_left;
};

struct jpeg_dc_predictors
{
    int last_dc_val[4];
};

struct jpeg_huff_entropy_decoder
{
    jpeg_entropy_decoder pub;
    jpeg_bitread_state bitstate;
    jpeg_dc_predictors saved;
    unsigned int restarts_to_go;
    jpeg_huffman_derived_table *dc_derived_tbls[NUM_HUFF_TBLS];
    jpeg_huffman_derived_table *ac_derived_tbls[NUM_HUFF_TBLS];
    jpeg_huffman_derived_table *dc_cur_tbls[D_MAX_BLOCKS_IN_MCU];
    jpeg_huffman_derived_table *ac_cur_tbls[D_MAX_BLOCKS_IN_MCU];
    boolean dc_needed[D_MAX_BLOCKS_IN_MCU];
    boolean ac_needed[D_MAX_BLOCKS_IN_MCU];
};

extern "C" void jpeg_make_d_derived_tbl(j_decompress_ptr, boolean, int, jpeg_huffman_derived_table **);
extern "C" boolean decode_mcu(j_decompress_ptr, JBLOCK **);

extern "C" void start_pass_huff_decoder(j_decompress_ptr cinfo)
{
    jpeg_huff_entropy_decoder *entropy = reinterpret_cast<jpeg_huff_entropy_decoder *>(cinfo->entropy);
    int ci, block, dc, ac;
    jpeg_huffman_derived_table **table;
    jpeg_component_info *component;

    if (cinfo->Ss != 0 || cinfo->Se != 63 || cinfo->Ah != 0 || cinfo->Al != 0)
    {
        cinfo->err->msg_code = JWRN_NOT_SEQUENTIAL;
        cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
    }

    for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
    {
        component = cinfo->cur_comp_info[ci];
        dc = component->dc_tbl_no;
        ac = component->ac_tbl_no;
        table = &entropy->dc_derived_tbls[dc];
        jpeg_make_d_derived_tbl(cinfo, TRUE, dc, table);
        table = &entropy->ac_derived_tbls[ac];
        jpeg_make_d_derived_tbl(cinfo, FALSE, ac, table);
        entropy->saved.last_dc_val[ci] = 0;
    }

    for (block = 0; block < cinfo->blocks_in_MCU; ++block)
    {
        ci = cinfo->MCU_membership[block];
        component = cinfo->cur_comp_info[ci];
        entropy->dc_cur_tbls[block] = entropy->dc_derived_tbls[component->dc_tbl_no];
        entropy->ac_cur_tbls[block] = entropy->ac_derived_tbls[component->ac_tbl_no];
        if (component->component_needed)
        {
            entropy->dc_needed[block] = TRUE;
            entropy->ac_needed[block] = component->DCT_scaled_size > 1;
        }
        else
            entropy->dc_needed[block] = entropy->ac_needed[block] = FALSE;
    }

    entropy->bitstate.bits_left = 0;
    entropy->bitstate.get_buffer = 0;
    entropy->pub.insufficient_data = FALSE;
    entropy->restarts_to_go = cinfo->restart_interval;
}

extern "C" void jinit_huff_decoder(j_decompress_ptr cinfo)
{
    jpeg_huff_entropy_decoder *entropy = static_cast<jpeg_huff_entropy_decoder *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_huff_entropy_decoder)));
    cinfo->entropy = &entropy->pub;
    entropy->pub.start_pass = start_pass_huff_decoder;
    entropy->pub.decode_mcu = decode_mcu;
    for (int i = 0; i < NUM_HUFF_TBLS; ++i)
        entropy->dc_derived_tbls[i] = entropy->ac_derived_tbls[i] = NULL;
}

struct jpeg_huffman_derived_table
{
    int maxcode[18];
    int valoffset[17];
    JHUFF_TBL *pub;
    int look_nbits[256];
    unsigned char look_sym[256];
};

extern "C" void jpeg_make_d_derived_tbl(j_decompress_ptr cinfo, boolean isDC, int index, jpeg_huffman_derived_table **derived)
{
    enum
    {
        JERR_NO_HUFF_TABLE = 50,
        JERR_BAD_HUFF_TABLE = 8,
        HUFF_LOOKAHEAD = 8,
        HUFF_LOOKUP_SIZE = 1 << HUFF_LOOKAHEAD,
    };
    JHUFF_TBL *huffTable;
    jpeg_huffman_derived_table *table;
    int p, i, length, size, symbols;
    int lookBits, repeats;
    char huffSize[257];
    unsigned int huffCode[257];
    unsigned int code;

    if (index < 0 || index >= NUM_HUFF_TBLS)
    {
        cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
        cinfo->err->msg_parm.i[0] = index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    huffTable = isDC ? cinfo->dc_huff_tbl_ptrs[index] : cinfo->ac_huff_tbl_ptrs[index];
    if (!huffTable)
    {
        cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
        cinfo->err->msg_parm.i[0] = index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (!*derived)
        *derived = static_cast<jpeg_huffman_derived_table *>(
            cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_huffman_derived_table)));
    table = *derived;
    table->pub = huffTable;

    p = 0;
    for (length = 1; length <= 16; ++length)
    {
        i = huffTable->bits[length];
        if (i < 0 || p + i > 256)
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        while (i--)
            huffSize[p++] = (char)length;
    }
    huffSize[p] = 0;
    symbols = p;

    code = 0;
    size = huffSize[0];
    p = 0;
    while (huffSize[p])
    {
        while ((int)huffSize[p] == size)
        {
            huffCode[p++] = code;
            ++code;
        }
        if ((int)code >= (1 << size))
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        code <<= 1;
        ++size;
    }

    p = 0;
    for (length = 1; length <= 16; ++length)
    {
        if (huffTable->bits[length])
        {
            table->valoffset[length] = p - (int)huffCode[p];
            p += huffTable->bits[length];
            table->maxcode[length] = huffCode[p - 1];
        }
        else
            table->maxcode[length] = -1;
    }
    table->maxcode[17] = 0xFFFFF;
    memset(table->look_nbits, 0, sizeof(table->look_nbits));

    p = 0;
    for (length = 1; length <= HUFF_LOOKAHEAD; ++length)
    {
        for (i = 1; i <= huffTable->bits[length]; ++i, ++p)
        {
            lookBits = huffCode[p] << (HUFF_LOOKAHEAD - length);
            for (repeats = 1 << (HUFF_LOOKAHEAD - length); repeats > 0; --repeats)
            {
                table->look_nbits[lookBits] = length;
                table->look_sym[lookBits] = huffTable->huffval[p];
                ++lookBits;
            }
        }
    }
    if (isDC)
    {
        for (i = 0; i < symbols; ++i)
        {
            int value = huffTable->huffval[i];
            if (value < 0 || value > 15)
            {
                cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
        }
    }
}

struct jpeg_bitread_working_state
{
    const JOCTET *next_input_byte;
    size_t bytes_in_buffer;
    int get_buffer;
    int bits_left;
    j_decompress_ptr cinfo;
};

extern "C" boolean jpeg_fill_bit_buffer(jpeg_bitread_working_state *state, int buffer, int bits, int needed)
{
    enum { MIN_GET_BITS = 25, JWRN_HIT_MARKER = 117 };
    const JOCTET *next = state->next_input_byte;
    size_t remaining = state->bytes_in_buffer;
    j_decompress_ptr cinfo = state->cinfo;

    if (cinfo->unread_marker == 0)
    {
        while (bits < MIN_GET_BITS)
        {
            int c;
            if (remaining == 0)
            {
                if (!cinfo->src->fill_input_buffer(cinfo))
                    return FALSE;
                next = cinfo->src->next_input_byte;
                remaining = cinfo->src->bytes_in_buffer;
            }
            --remaining;
            c = *next++;
            if (c == 0xFF)
            {
                do
                {
                    if (remaining == 0)
                    {
                        if (!cinfo->src->fill_input_buffer(cinfo))
                            return FALSE;
                        next = cinfo->src->next_input_byte;
                        remaining = cinfo->src->bytes_in_buffer;
                    }
                    --remaining;
                    c = *next++;
                } while (c == 0xFF);

                if (c == 0)
                    c = 0xFF;
                else
                {
                    cinfo->unread_marker = c;
                    goto no_more_bytes;
                }
            }

            buffer = (int)(((unsigned int)buffer << 8) | c);
            bits += 8;
        }
    }
    else
    {
    no_more_bytes:
        if (bits < needed)
        {
            if (!cinfo->entropy->insufficient_data)
            {
                cinfo->err->msg_code = JWRN_HIT_MARKER;
                cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(cinfo), -1);
                cinfo->entropy->insufficient_data = TRUE;
            }
            buffer = (int)((unsigned int)buffer << (MIN_GET_BITS - bits));
            bits = MIN_GET_BITS;
        }
    }

    state->next_input_byte = next;
    state->bytes_in_buffer = remaining;
    state->get_buffer = buffer;
    state->bits_left = bits;
    return TRUE;
}

extern "C" int jpeg_huff_decode(jpeg_bitread_working_state *state, int buffer, int bits,
                               jpeg_huffman_derived_table *table, int minBits)
{
    enum { JWRN_HUFF_BAD_CODE = 118 };
    int length = minBits;
    int code;

    if (bits < length)
    {
        if (!jpeg_fill_bit_buffer(state, buffer, bits, length))
            return -1;
        buffer = state->get_buffer;
        bits = state->bits_left;
    }
    code = (buffer >> (bits -= length)) & ((1 << length) - 1);

    while (code > table->maxcode[length])
    {
        code <<= 1;
        if (bits < 1)
        {
            if (!jpeg_fill_bit_buffer(state, buffer, bits, 1))
                return -1;
            buffer = state->get_buffer;
            bits = state->bits_left;
        }
        code |= (buffer >> --bits) & 1;
        ++length;
    }

    state->get_buffer = buffer;
    state->bits_left = bits;
    if (length > 16)
    {
        state->cinfo->err->msg_code = JWRN_HUFF_BAD_CODE;
        state->cinfo->err->emit_message(reinterpret_cast<j_common_ptr>(state->cinfo), -1);
        return 0;
    }
    const int index = code + table->valoffset[length];
    return table->pub->huffval[index];
}

// HUFF_EXTEND's tables, libjpeg's extend_test and extend_offset (jdhuff.c): 2^(n-1), and ((-1) << n) + 1
extern "C" const int jpegHuffExtendTest[16] = {
    0, 0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040, 0x0080, 0x0100, 0x0200, 0x0400, 0x0800, 0x1000, 0x2000,
    0x4000
};
extern "C" const int jpegHuffExtendOffset[16] = {
    0, ((-1) << 1) + 1, ((-1) << 2) + 1, ((-1) << 3) + 1, ((-1) << 4) + 1, ((-1) << 5) + 1, ((-1) << 6) + 1,
    ((-1) << 7) + 1, ((-1) << 8) + 1, ((-1) << 9) + 1, ((-1) << 10) + 1, ((-1) << 11) + 1, ((-1) << 12) + 1,
    ((-1) << 13) + 1, ((-1) << 14) + 1, ((-1) << 15) + 1
};
extern "C" const int jpeg_natural_order[80];

static inline boolean process_restart(j_decompress_ptr cinfo)
{
    jpeg_huff_entropy_decoder *entropy = reinterpret_cast<jpeg_huff_entropy_decoder *>(cinfo->entropy);
    cinfo->marker->discarded_bytes += entropy->bitstate.bits_left / 8;
    entropy->bitstate.bits_left = 0;
    if (!cinfo->marker->read_restart_marker(cinfo))
        return FALSE;
    for (int ci = 0; ci < cinfo->comps_in_scan; ++ci)
        entropy->saved.last_dc_val[ci] = 0;
    entropy->restarts_to_go = cinfo->restart_interval;
    if (!cinfo->unread_marker)
        entropy->pub.insufficient_data = FALSE;
    return TRUE;
}

#define CHECK_BIT_BUFFER(count) \
    if (bits < (count)) \
    { \
        if (!jpeg_fill_bit_buffer(&reader, buffer, bits, count)) \
            return FALSE; \
        buffer = reader.get_buffer; \
        bits = reader.bits_left; \
    }

#define GET_BITS(count) ((buffer >> (bits -= (count))) & ((1 << (count)) - 1))
#define PEEK_BITS(count) ((buffer >> (bits - (count))) & ((1 << (count)) - 1))
#define HUFF_EXTEND(value, count) ((value) < jpegHuffExtendTest[count] ? (value) + jpegHuffExtendOffset[count] : (value))
#define HUFF_DECODE(result, table, slow) \
    { \
        int count, look; \
        if (bits < 8) \
        { \
            if (!jpeg_fill_bit_buffer(&reader, buffer, bits, 0)) \
                return FALSE; \
            buffer = reader.get_buffer; \
            bits = reader.bits_left; \
            if (bits < 8) \
            { \
                count = 1; \
                goto slow; \
            } \
        } \
        look = PEEK_BITS(8); \
        if ((count = table->look_nbits[look]) != 0) \
        { \
            bits -= count; \
            result = table->look_sym[look]; \
        } \
        else \
        { \
            count = 9; \
        slow: \
            if ((result = jpeg_huff_decode(&reader, buffer, bits, table, count)) < 0) \
                return FALSE; \
            buffer = reader.get_buffer; \
            bits = reader.bits_left; \
        } \
    }

extern "C" boolean decode_mcu(j_decompress_ptr cinfo, JBLOCK **data)
{
    jpeg_huff_entropy_decoder *entropy = reinterpret_cast<jpeg_huff_entropy_decoder *>(cinfo->entropy);
    int blockIndex;
    int buffer, bits;
    jpeg_bitread_working_state reader;
    jpeg_dc_predictors state;

    if (cinfo->restart_interval)
        if (entropy->restarts_to_go == 0)
            if (!process_restart(cinfo))
                return FALSE;

    if (!entropy->pub.insufficient_data)
    {
        reader.cinfo = cinfo;
        reader.next_input_byte = cinfo->src->next_input_byte;
        reader.bytes_in_buffer = cinfo->src->bytes_in_buffer;
        buffer = entropy->bitstate.get_buffer;
        bits = entropy->bitstate.bits_left;
        state = entropy->saved;

        for (blockIndex = 0; blockIndex < cinfo->blocks_in_MCU; ++blockIndex)
        {
            JBLOCK *block = data[blockIndex];
            jpeg_huffman_derived_table *dc = entropy->dc_cur_tbls[blockIndex];
            jpeg_huffman_derived_table *ac = entropy->ac_cur_tbls[blockIndex];
            int value, k, run;

            HUFF_DECODE(value, dc, slow_dc);
            if (value)
            {
                CHECK_BIT_BUFFER(value);
                run = GET_BITS(value);
                value = HUFF_EXTEND(run, value);
            }
            if (entropy->dc_needed[blockIndex])
            {
                int component = cinfo->MCU_membership[blockIndex];
                value += state.last_dc_val[component];
                state.last_dc_val[component] = value;
                (*block)[0] = (short)value;
            }

            if (entropy->ac_needed[blockIndex])
            {
                for (k = 1; k < 64; ++k)
                {
                    HUFF_DECODE(value, ac, slow_ac);
                    run = value >> 4;
                    value &= 0xF;
                    if (value)
                    {
                        k += run;
                        CHECK_BIT_BUFFER(value);
                        run = GET_BITS(value);
                        value = HUFF_EXTEND(run, value);
                        (*block)[jpeg_natural_order[k]] = (short)value;
                    }
                    else
                    {
                        if (run != 15)
                            break;
                        k += 15;
                    }
                }
            }
            else
            {
                for (k = 1; k < 64; ++k)
                {
                    HUFF_DECODE(value, ac, slow_skipped_ac);
                    run = value >> 4;
                    value &= 0xF;
                    if (value)
                    {
                        k += run;
                        CHECK_BIT_BUFFER(value);
                        bits -= value;
                    }
                    else
                    {
                        if (run != 15)
                            break;
                        k += 15;
                    }
                }
            }
        }

        cinfo->src->next_input_byte = reader.next_input_byte;
        cinfo->src->bytes_in_buffer = reader.bytes_in_buffer;
        entropy->bitstate.get_buffer = buffer;
        entropy->bitstate.bits_left = bits;
        entropy->saved = state;
    }

    --entropy->restarts_to_go;
    return TRUE;
}

#undef HUFF_DECODE
#undef HUFF_EXTEND
#undef PEEK_BITS
#undef GET_BITS
#undef CHECK_BIT_BUFFER
