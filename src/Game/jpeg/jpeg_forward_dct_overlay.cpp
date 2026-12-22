#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_NOT_COMPILED = 48, JERR_NO_QUANT_TABLE = 52,
       DCTSIZE = 8, DCTSIZE2 = DCTSIZE * DCTSIZE, CENTER_SAMPLE = 128 };

struct jpeg_forward_dct_controller
{
    jpeg_forward_dct pub;
    void (*int_dct)(int *);
    int *divisors[4];
    void (*float_dct)(float *);
    float *float_divisors[4];
};

extern "C" const double forward_dct_scales[8] =
{
    1.0,
    1.3870398998260498,
    1.3065630197525024,
    1.1758755445480347,
    1.0,
    0.78569495677948,
    0.5411961078643799,
    0.27589938044548035,
};

extern "C" void start_pass_fdct(j_compress_ptr cinfo)
{
    jpeg_forward_dct_controller *fdct = reinterpret_cast<jpeg_forward_dct_controller *>(cinfo->fdct);
    int ci;
    jpeg_component_info *component;
    int i;
    JQUANT_TBL *quant;
    float *divisors;

    for (ci = 0, component = cinfo->comp_info; ci < cinfo->num_components; ++ci, ++component)
    {
        int table = component->quant_tbl_no;
        if (table < 0 || table >= NUM_QUANT_TBLS || cinfo->quant_tbl_ptrs[table] == NULL)
        {
            cinfo->err->msg_code = JERR_NO_QUANT_TABLE;
            cinfo->err->msg_parm.i[0] = table;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        quant = cinfo->quant_tbl_ptrs[table];
        switch (cinfo->dct_method)
        {
        case JDCT_FLOAT:
        {
            if (fdct->float_divisors[table] == NULL)
                fdct->float_divisors[table] = static_cast<float *>(cinfo->mem->alloc_small(
                    reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, DCTSIZE2 * sizeof(float)));
            divisors = fdct->float_divisors[table];
            i = 0;
            for (int row = 0; row < DCTSIZE; ++row)
            {
                for (int col = 0; col < DCTSIZE; ++col, ++i)
                    divisors[i] = static_cast<float>(1.0 / (quant->quantval[i] *
                        forward_dct_scales[row] * forward_dct_scales[col] * 8.0));
            }
            break;
        }
        default:
            cinfo->err->msg_code = JERR_NOT_COMPILED;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            break;
        }
    }
}

extern "C" void forward_DCT_float(j_compress_ptr cinfo, jpeg_component_info *component,
    JSAMPARRAY samples, JBLOCK *blocks, JDIMENSION start_row, JDIMENSION start_col, JDIMENSION num_blocks)
{
    jpeg_forward_dct_controller *fdct = reinterpret_cast<jpeg_forward_dct_controller *>(cinfo->fdct);
    void (*transform)(float *) = fdct->float_dct;
    float *divisors = fdct->float_divisors[component->quant_tbl_no];
    float workspace[DCTSIZE2];
    samples += start_row;
    for (JDIMENSION block = 0; block < num_blocks; ++block, start_col += DCTSIZE)
    {
        float *dest = workspace;
        JSAMPROW input;
        int row;
        for (row = 0; row < DCTSIZE; ++row)
        {
            input = samples[row] + start_col;
            for (int col = 0; col < DCTSIZE; ++col)
                *dest++ = static_cast<int>(*input++) - CENTER_SAMPLE;
        }
        transform(workspace);
        for (int i = 0; i < DCTSIZE2; ++i)
            blocks[block][i] = static_cast<short>(static_cast<int>(workspace[i] * divisors[i] + 16384.5f) - 16384);
    }
}

extern "C" void jpeg_fdct_float(float *);

extern "C" void jinit_forward_dct(j_compress_ptr cinfo)
{
    jpeg_forward_dct_controller *fdct = static_cast<jpeg_forward_dct_controller *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_forward_dct_controller)));
    cinfo->fdct = &fdct->pub;
    fdct->pub.start_pass = start_pass_fdct;
    switch (cinfo->dct_method)
    {
    case JDCT_FLOAT:
        fdct->pub.forward_DCT = forward_DCT_float;
        fdct->float_dct = jpeg_fdct_float;
        break;
    default:
        cinfo->err->msg_code = JERR_NOT_COMPILED;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
    for (int i = 0; i < NUM_QUANT_TBLS; ++i)
    {
        fdct->divisors[i] = NULL;
        fdct->float_divisors[i] = NULL;
    }
}
