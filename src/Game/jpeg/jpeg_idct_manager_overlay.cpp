#include "jpeglib.h"

#include <string.h>

struct jpeg_inverse_dct_controller
{
    jpeg_inverse_dct pub;
    int currentMethod[4];
};

extern "C" void jpeg_idct_float(j_decompress_ptr, jpeg_component_info *, short *, JSAMPARRAY, JDIMENSION);

extern "C" void start_pass_idctmgr(j_decompress_ptr cinfo)
{
    enum
    {
        JERR_BAD_DCTSIZE = 7,
        JERR_NOT_COMPILED = 48,
        DCTSIZE = 8,
    };

    const static double scale[DCTSIZE] = {
        1.0, 1.387039845F, 1.306562965F, 1.175875602F,
        1.0, 0.785694958F, 0.541196100F, 0.275899379F,
    };

    jpeg_inverse_dct_controller *idct = reinterpret_cast<jpeg_inverse_dct_controller *>(cinfo->idct);
    int componentIndex, i;
    jpeg_component_info *component;
    int method = 0;
    InverseDct inverse = NULL;
    JQUANT_TBL *quant;
    for (componentIndex = 0, component = cinfo->comp_info; componentIndex < cinfo->num_components;
         ++componentIndex, ++component)
    {
        switch (component->DCT_scaled_size)
        {
        case DCTSIZE:
            switch (cinfo->dct_method)
            {
            case JDCT_FLOAT:
                method = JDCT_FLOAT;
                inverse = jpeg_idct_float;
                break;
            default:
                cinfo->err->msg_code = JERR_NOT_COMPILED;
                cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
                break;
            }
            break;
        default:
            cinfo->err->msg_code = JERR_BAD_DCTSIZE;
            cinfo->err->msg_parm.i[0] = component->DCT_scaled_size;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
            break;
        }
        idct->pub.inverse_DCT[componentIndex] = inverse;
        if (!component->component_needed || idct->currentMethod[componentIndex] == method)
            continue;
        quant = component->quant_table;
        if (!quant)
            continue;
        idct->currentMethod[componentIndex] = method;

        switch (method)
        {
        case JDCT_FLOAT:
        {
            float *table = static_cast<float *>(component->dct_table);
            i = 0;
            for (int row = 0; row < DCTSIZE; ++row)
            {
                for (int col = 0; col < DCTSIZE; ++col)
                {
                    table[i] = (float)((double)quant->quantval[i] * scale[row] * scale[col]);
                    ++i;
                }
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

extern "C" void jinit_inverse_dct(j_decompress_ptr cinfo)
{
    enum
    {
        JPOOL_IMAGE = 1,
        DCTSIZE2 = 64,
    };
    jpeg_inverse_dct_controller *idct = static_cast<jpeg_inverse_dct_controller *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_inverse_dct_controller)));
    cinfo->idct = &idct->pub;
    idct->pub.start_pass = start_pass_idctmgr;
    int index;
    jpeg_component_info *component;
    for (index = 0, component = cinfo->comp_info; index < cinfo->num_components; ++index, ++component)
    {
        component->dct_table = cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, DCTSIZE2 * sizeof(float));
        memset(component->dct_table, 0, DCTSIZE2 * sizeof(float));
        idct->currentMethod[index] = -1;
    }
}
