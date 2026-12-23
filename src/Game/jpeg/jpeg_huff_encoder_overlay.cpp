#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_HUFF_TABLE = 8, JERR_CANT_SUSPEND = 24,
       JERR_HUFF_CLEN_OVERFLOW = 39, JERR_HUFF_MISSING_CODE = 40, JERR_NO_HUFF_TABLE = 50, HUFF_COUNT = 257 };

struct HuffmanCodes
{
    unsigned int code[256];
    char size[256];
};

struct HuffmanState
{
    int put_buffer;
    int put_bits;
    int last_dc[4];
};

struct HuffmanEncoder
{
    jpeg_entropy_encoder pub;
    HuffmanState saved;
    unsigned int restarts_to_go;
    int next_restart_num;
    HuffmanCodes *dc_derived[4];
    HuffmanCodes *ac_derived[4];
    long *dc_count[4];
    long *ac_count[4];
};

struct HuffmanWork
{
    JOCTET *next_output;
    size_t free_in_buffer;
    HuffmanState cur;
    j_compress_ptr cinfo;
};

extern "C" void *memset(void *, int, size_t);
extern "C" boolean encode_mcu_gather(j_compress_ptr, JBLOCK **);
extern "C" void finish_pass_gather(j_compress_ptr);
extern "C" boolean encode_mcu_huff(j_compress_ptr, JBLOCK **);
extern "C" void finish_pass_huff(j_compress_ptr);
extern "C" void jpeg_make_c_derived_tbl(j_compress_ptr, boolean, int, HuffmanCodes **);
extern "C" boolean encode_one_block(HuffmanWork *, const short *, int, HuffmanCodes *, HuffmanCodes *);

extern "C" void start_pass_huff_encoder(j_compress_ptr cinfo, boolean gather)
{
    HuffmanEncoder *entropy = reinterpret_cast<HuffmanEncoder *>(cinfo->entropy);
    int ci, dc, ac;
    jpeg_component_info *component;

    if (gather)
    {
        entropy->pub.encode_mcu = encode_mcu_gather;
        entropy->pub.finish_pass = finish_pass_gather;
    }
    else
    {
        entropy->pub.encode_mcu = encode_mcu_huff;
        entropy->pub.finish_pass = finish_pass_huff;
    }
    for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
    {
        component = cinfo->cur_comp_info[ci];
        dc = component->dc_tbl_no;
        ac = component->ac_tbl_no;
        if (gather)
        {
            if (dc < 0 || dc >= NUM_HUFF_TBLS)
            {
                cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
                cinfo->err->msg_parm.i[0] = dc;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            if (ac < 0 || ac >= NUM_HUFF_TBLS)
            {
                cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
                cinfo->err->msg_parm.i[0] = ac;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            if (entropy->dc_count[dc] == NULL)
                entropy->dc_count[dc] = static_cast<long *>(cinfo->mem->alloc_small(
                    reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, HUFF_COUNT * sizeof(long)));
            memset(entropy->dc_count[dc], 0, HUFF_COUNT * sizeof(long));
            if (entropy->ac_count[ac] == NULL)
                entropy->ac_count[ac] = static_cast<long *>(cinfo->mem->alloc_small(
                    reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, HUFF_COUNT * sizeof(long)));
            memset(entropy->ac_count[ac], 0, HUFF_COUNT * sizeof(long));
        }
        else
        {
            jpeg_make_c_derived_tbl(cinfo, TRUE, dc, &entropy->dc_derived[dc]);
            jpeg_make_c_derived_tbl(cinfo, FALSE, ac, &entropy->ac_derived[ac]);
        }
        entropy->saved.last_dc[ci] = 0;
    }
    entropy->saved.put_buffer = 0;
    entropy->saved.put_bits = 0;
    entropy->restarts_to_go = cinfo->restart_interval;
    entropy->next_restart_num = 0;
}

extern "C" void jpeg_make_c_derived_tbl(j_compress_ptr cinfo, boolean is_dc, int table_index, HuffmanCodes **derived)
{
    JHUFF_TBL *source;
    HuffmanCodes *dest;
    int p, i, length, count, size, max_symbol;
    char sizes[HUFF_COUNT];
    unsigned int codes[HUFF_COUNT];
    unsigned int code;

    if (table_index < 0 || table_index >= NUM_HUFF_TBLS)
    {
        cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
        cinfo->err->msg_parm.i[0] = table_index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    source = is_dc ? cinfo->dc_huff_tbl_ptrs[table_index] : cinfo->ac_huff_tbl_ptrs[table_index];
    if (source == NULL)
    {
        cinfo->err->msg_code = JERR_NO_HUFF_TABLE;
        cinfo->err->msg_parm.i[0] = table_index;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (*derived == NULL)
        *derived = static_cast<HuffmanCodes *>(cinfo->mem->alloc_small(
            reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(HuffmanCodes)));
    dest = *derived;

    p = 0;
    for (length = 1; length <= 16; ++length)
    {
        i = source->bits[length];
        if (i < 0 || p + i > 256)
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        while (i--)
            sizes[p++] = static_cast<char>(length);
    }
    sizes[p] = 0;
    count = p;

    code = 0;
    size = sizes[0];
    p = 0;
    while (sizes[p])
    {
        while (sizes[p] == size)
            codes[p++] = code++;
        if (static_cast<int>(code) >= (1 << size))
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        code <<= 1;
        ++size;
    }

    memset(dest->size, 0, sizeof(dest->size));
    max_symbol = is_dc ? 15 : 255;
    for (p = 0; p < count; ++p)
    {
        i = source->huffval[p];
        if (i < 0 || i > max_symbol || dest->size[i])
        {
            cinfo->err->msg_code = JERR_BAD_HUFF_TABLE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        dest->code[i] = codes[p];
        dest->size[i] = sizes[p];
    }
}

inline boolean dump_buffer(HuffmanWork *state)
{
    jpeg_destination_mgr *dest = state->cinfo->dest;
    if (!dest->empty_output_buffer(state->cinfo))
        return FALSE;
    state->next_output = dest->next_output_byte;
    state->free_in_buffer = dest->free_in_buffer;
    return TRUE;
}

#define EMIT_BYTE(state, byte) \
    { \
        *(state)->next_output++ = static_cast<JOCTET>(byte); \
        if (--(state)->free_in_buffer == 0) \
            if (!dump_buffer(state)) \
                return FALSE; \
    }

extern "C" boolean emit_bits(HuffmanWork *state, unsigned int code, int size)
{
    int buffer = code;
    int bits = state->cur.put_bits;
    if (size == 0)
    {
        state->cinfo->err->msg_code = JERR_HUFF_MISSING_CODE;
        state->cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(state->cinfo));
    }
    buffer &= (1 << size) - 1;
    bits += size;
    buffer <<= 24 - bits;
    buffer |= state->cur.put_buffer;
    while (bits >= 8)
    {
        int byte = (buffer >> 16) & 0xFF;
        EMIT_BYTE(state, byte);
        if (byte == 0xFF)
            EMIT_BYTE(state, 0);
        buffer <<= 8;
        bits -= 8;
    }
    state->cur.put_buffer = buffer;
    state->cur.put_bits = bits;
    return TRUE;
}

extern "C" const int jpeg_natural_order[80];

extern "C" boolean encode_one_block(HuffmanWork *state, const short *block, int last_dc,
                                  HuffmanCodes *dc, HuffmanCodes *ac)
{
    enum { JERR_BAD_DCT_COEF = 6, MAX_COEF_BITS = 10, DCTSIZE2 = 64 };
    int value, amplitude, nbits;
    int k, run;

    value = amplitude = block[0] - last_dc;
    if (value < 0)
    {
        value = -value;
        --amplitude;
    }
    nbits = 0;
    while (value)
    {
        ++nbits;
        value >>= 1;
    }
    if (nbits > MAX_COEF_BITS + 1)
    {
        state->cinfo->err->msg_code = JERR_BAD_DCT_COEF;
        state->cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(state->cinfo));
    }
    if (!emit_bits(state, dc->code[nbits], dc->size[nbits]))
        return FALSE;
    if (nbits)
        if (!emit_bits(state, amplitude, nbits))
            return FALSE;

    run = 0;
    for (k = 1; k < DCTSIZE2; ++k)
    {
        if ((value = block[jpeg_natural_order[k]]) == 0)
            ++run;
        else
        {
            while (run > 15)
            {
                if (!emit_bits(state, ac->code[0xF0], ac->size[0xF0]))
                    return FALSE;
                run -= 16;
            }
            amplitude = value;
            if (value < 0)
            {
                value = -value;
                --amplitude;
            }
            nbits = 1;
            while ((value >>= 1))
                ++nbits;
            if (nbits > MAX_COEF_BITS)
            {
                state->cinfo->err->msg_code = JERR_BAD_DCT_COEF;
                state->cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(state->cinfo));
            }
            int symbol = (run << 4) + nbits;
            if (!emit_bits(state, ac->code[symbol], ac->size[symbol]))
                return FALSE;
            if (!emit_bits(state, amplitude, nbits))
                return FALSE;
            run = 0;
        }
    }
    if (run > 0)
        if (!emit_bits(state, ac->code[0], ac->size[0]))
            return FALSE;
    return TRUE;
}

inline boolean flush_bits(HuffmanWork *state)
{
    if (!emit_bits(state, 0x7F, 7))
        return FALSE;
    state->cur.put_buffer = 0;
    state->cur.put_bits = 0;
    return TRUE;
}

extern "C" boolean emit_restart(HuffmanWork *state, int restart)
{
    if (!flush_bits(state))
        return FALSE;
    EMIT_BYTE(state, 0xFF);
    EMIT_BYTE(state, 0xD0 + restart);
    for (int ci = 0; ci < state->cinfo->comps_in_scan; ++ci)
        state->cur.last_dc[ci] = 0;
    return TRUE;
}

extern "C" boolean encode_mcu_huff(j_compress_ptr cinfo, JBLOCK **mcu)
{
    HuffmanEncoder *entropy = reinterpret_cast<HuffmanEncoder *>(cinfo->entropy);
    HuffmanWork state;
    int block, ci;
    jpeg_component_info *component;

    state.next_output = cinfo->dest->next_output_byte;
    state.free_in_buffer = cinfo->dest->free_in_buffer;
    state.cur = entropy->saved;
    state.cinfo = cinfo;
    if (cinfo->restart_interval)
        if (entropy->restarts_to_go == 0)
            if (!emit_restart(&state, entropy->next_restart_num))
                return FALSE;
    for (block = 0; block < cinfo->blocks_in_MCU; ++block)
    {
        ci = cinfo->MCU_membership[block];
        component = cinfo->cur_comp_info[ci];
        if (!encode_one_block(&state, *mcu[block], state.cur.last_dc[ci],
            entropy->dc_derived[component->dc_tbl_no], entropy->ac_derived[component->ac_tbl_no]))
            return FALSE;
        state.cur.last_dc[ci] = (*mcu[block])[0];
    }
    cinfo->dest->next_output_byte = state.next_output;
    cinfo->dest->free_in_buffer = state.free_in_buffer;
    entropy->saved = state.cur;
    if (cinfo->restart_interval)
    {
        if (entropy->restarts_to_go == 0)
        {
            entropy->restarts_to_go = cinfo->restart_interval;
            ++entropy->next_restart_num;
            entropy->next_restart_num &= 7;
        }
        --entropy->restarts_to_go;
    }
    return TRUE;
}

extern "C" void finish_pass_huff(j_compress_ptr cinfo)
{
    HuffmanEncoder *entropy = reinterpret_cast<HuffmanEncoder *>(cinfo->entropy);
    HuffmanWork state;

    state.next_output = cinfo->dest->next_output_byte;
    state.free_in_buffer = cinfo->dest->free_in_buffer;
    state.cur = entropy->saved;
    state.cinfo = cinfo;
    if (!flush_bits(&state))
    {
        cinfo->err->msg_code = JERR_CANT_SUSPEND;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    cinfo->dest->next_output_byte = state.next_output;
    cinfo->dest->free_in_buffer = state.free_in_buffer;
    entropy->saved = state.cur;
}

extern "C" void count_one_block(j_compress_ptr cinfo, const short *block, int last_dc, long *dc, long *ac)
{
    enum { JERR_BAD_DCT_COEF = 6, MAX_COEF_BITS = 10, DCTSIZE2 = 64 };
    int value, nbits;
    int k, run;

    value = block[0] - last_dc;
    if (value < 0)
        value = -value;
    nbits = 0;
    while (value)
    {
        ++nbits;
        value >>= 1;
    }
    if (nbits > MAX_COEF_BITS + 1)
    {
        cinfo->err->msg_code = JERR_BAD_DCT_COEF;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    ++dc[nbits];
    run = 0;
    for (k = 1; k < DCTSIZE2; ++k)
    {
        if ((value = block[jpeg_natural_order[k]]) == 0)
            ++run;
        else
        {
            while (run > 15)
            {
                ++ac[0xF0];
                run -= 16;
            }
            if (value < 0)
                value = -value;
            nbits = 1;
            while ((value >>= 1))
                ++nbits;
            if (nbits > MAX_COEF_BITS)
            {
                cinfo->err->msg_code = JERR_BAD_DCT_COEF;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            ++ac[(run << 4) + nbits];
            run = 0;
        }
    }
    if (run > 0)
        ++ac[0];
}

extern "C" boolean encode_mcu_gather(j_compress_ptr cinfo, JBLOCK **mcu)
{
    HuffmanEncoder *entropy = reinterpret_cast<HuffmanEncoder *>(cinfo->entropy);
    int block, ci;
    jpeg_component_info *component;

    if (cinfo->restart_interval)
    {
        if (entropy->restarts_to_go == 0)
        {
            for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
                entropy->saved.last_dc[ci] = 0;
            entropy->restarts_to_go = cinfo->restart_interval;
        }
        --entropy->restarts_to_go;
    }
    for (block = 0; block < cinfo->blocks_in_MCU; ++block)
    {
        ci = cinfo->MCU_membership[block];
        component = cinfo->cur_comp_info[ci];
        count_one_block(cinfo, *mcu[block], entropy->saved.last_dc[ci],
            entropy->dc_count[component->dc_tbl_no], entropy->ac_count[component->ac_tbl_no]);
        entropy->saved.last_dc[ci] = (*mcu[block])[0];
    }
    return TRUE;
}

extern "C" void *memcpy(void *, const void *, size_t);

extern "C" void jpeg_gen_optimal_table(j_compress_ptr cinfo, JHUFF_TBL *table, long *frequency)
{
    enum { MAX_CODE_LENGTH = 32, MAX_JPEG_CODE_LENGTH = 16, PSEUDO_SYMBOL = HUFF_COUNT - 1,
           LAST_REAL_SYMBOL = PSEUDO_SYMBOL - 1 };
    JOCTET bits[MAX_CODE_LENGTH + 1];
    int codeLength[HUFF_COUNT];
    int nextSymbol[HUFF_COUNT];
    int first, second, i, j, position;
    long leastFrequency;

    memset(bits, 0, sizeof(bits));
    memset(codeLength, 0, sizeof(codeLength));
    for (i = 0; i < HUFF_COUNT; ++i)
        nextSymbol[i] = -1;

    // Reserve the all-ones code for a pseudo-symbol.
    frequency[PSEUDO_SYMBOL] = 1;

    for (;;)
    {
        first = -1;
        leastFrequency = 1000000000L;
        for (i = 0; i <= PSEUDO_SYMBOL; ++i)
        {
            if (frequency[i] && frequency[i] <= leastFrequency)
            {
                leastFrequency = frequency[i];
                first = i;
            }
        }

        second = -1;
        leastFrequency = 1000000000L;
        for (i = 0; i <= PSEUDO_SYMBOL; ++i)
        {
            if (frequency[i] && frequency[i] <= leastFrequency && i != first)
            {
                leastFrequency = frequency[i];
                second = i;
            }
        }

        if (second < 0)
            break;

        frequency[first] += frequency[second];
        frequency[second] = 0;

        ++codeLength[first];
        while (nextSymbol[first] >= 0)
        {
            first = nextSymbol[first];
            ++codeLength[first];
        }

        nextSymbol[first] = second;
        ++codeLength[second];
        while (nextSymbol[second] >= 0)
        {
            second = nextSymbol[second];
            ++codeLength[second];
        }
    }

    for (i = 0; i <= PSEUDO_SYMBOL; ++i)
    {
        if (codeLength[i])
        {
            if (codeLength[i] > MAX_CODE_LENGTH)
            {
                cinfo->err->msg_code = JERR_HUFF_CLEN_OVERFLOW;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            }
            ++bits[codeLength[i]];
        }
    }

    // Redistribute longer codes to keep the table within JPEG's 16-bit limit.
    for (i = MAX_CODE_LENGTH; i > MAX_JPEG_CODE_LENGTH; --i)
    {
        while (bits[i] > 0)
        {
            j = i - 2;
            while (bits[j] == 0)
                --j;

            bits[i] -= 2;
            ++bits[i - 1];
            bits[j + 1] += 2;
            --bits[j];
        }
    }

    while (bits[i] == 0)
        --i;
    --bits[i];

    memcpy(table->bits, bits, sizeof(table->bits));
    position = 0;
    for (i = 1; i <= MAX_CODE_LENGTH; ++i)
        for (j = 0; j <= LAST_REAL_SYMBOL; ++j)
            if (codeLength[j] == i)
                table->huffval[position++] = static_cast<JOCTET>(j);

    table->sent_table = FALSE;
}

extern "C" JHUFF_TBL *jpeg_alloc_huff_table(j_common_ptr);

extern "C" void finish_pass_gather(j_compress_ptr cinfo)
{
    HuffmanEncoder *entropy = reinterpret_cast<HuffmanEncoder *>(cinfo->entropy);
    int ci, dc, ac;
    jpeg_component_info *component;
    JHUFF_TBL **table;
    boolean did_dc[NUM_HUFF_TBLS], did_ac[NUM_HUFF_TBLS];
    memset(did_dc, 0, sizeof(did_dc));
    memset(did_ac, 0, sizeof(did_ac));
    for (ci = 0; ci < cinfo->comps_in_scan; ++ci)
    {
        component = cinfo->cur_comp_info[ci];
        dc = component->dc_tbl_no;
        ac = component->ac_tbl_no;
        if (!did_dc[dc])
        {
            table = &cinfo->dc_huff_tbl_ptrs[dc];
            if (*table == NULL)
                *table = jpeg_alloc_huff_table(reinterpret_cast<j_common_ptr>(cinfo));
            jpeg_gen_optimal_table(cinfo, *table, entropy->dc_count[dc]);
            did_dc[dc] = TRUE;
        }
        if (!did_ac[ac])
        {
            table = &cinfo->ac_huff_tbl_ptrs[ac];
            if (*table == NULL)
                *table = jpeg_alloc_huff_table(reinterpret_cast<j_common_ptr>(cinfo));
            jpeg_gen_optimal_table(cinfo, *table, entropy->ac_count[ac]);
            did_ac[ac] = TRUE;
        }
    }
}

extern "C" void jinit_huff_encoder(j_compress_ptr cinfo)
{
    HuffmanEncoder *entropy = static_cast<HuffmanEncoder *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(HuffmanEncoder)));
    cinfo->entropy = &entropy->pub;
    entropy->pub.start_pass = start_pass_huff_encoder;
    for (int i = 0; i < NUM_HUFF_TBLS; ++i)
    {
        entropy->dc_derived[i] = entropy->ac_derived[i] = NULL;
        entropy->dc_count[i] = entropy->ac_count[i] = NULL;
    }
}

