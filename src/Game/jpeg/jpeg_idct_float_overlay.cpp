#include "jpeglib.h"

const int DCTWidth = 8;
const int SampleCenter = 128;
const int SampleMask = 1023;

// Scaled Arai, Agui and Nakajima inverse transform, first down columns and then across rows.
extern "C" void jpeg_idct_float(j_decompress_ptr cinfo, jpeg_component_info *component,
                                short *coefficients, JSAMPARRAY rows, JDIMENSION outputColumn)
{
    float x0, x1, x2, x3, x4, x5, x6, x7;
    float outer, inner, diff, sum;
    float rotate, diff53, sum17, diff17, sum35;
    short *input;
    const float *multipliers;
    float *column;
    JSAMPLE *output;
    JSAMPLE *range = cinfo->sample_range_limit + SampleCenter;
    int lineIndex;
    float workspace[DCTWidth * DCTWidth];

    input = coefficients;
    multipliers = static_cast<const float *>(component->dct_table);
    column = workspace;
    for (lineIndex = DCTWidth; lineIndex > 0; --lineIndex)
    {
        if (input[8] == 0 && input[16] == 0 && input[24] == 0 &&
            input[32] == 0 && input[40] == 0 && input[48] == 0 && input[56] == 0)
        {
            const float dc = input[0] * multipliers[0];
            column[0] = dc;
            column[8] = dc;
            column[16] = dc;
            column[24] = dc;
            column[32] = dc;
            column[40] = dc;
            column[48] = dc;
            column[56] = dc;
            ++input;
            ++multipliers;
            ++column;
            continue;
        }
        x0 = input[0] * multipliers[0];
        x1 = input[16] * multipliers[16];
        x2 = input[32] * multipliers[32];
        x3 = input[48] * multipliers[48];

        outer = x0 + x2;
        inner = x0 - x2;
        sum = x1 + x3;
        diff = (x1 - x3) * 1.414213562f - sum;
        x0 = outer + sum;
        x3 = outer - sum;
        x1 = inner + diff;
        x2 = inner - diff;

        x4 = input[8] * multipliers[8];
        x5 = input[24] * multipliers[24];
        x6 = input[40] * multipliers[40];
        x7 = input[56] * multipliers[56];
        sum35 = x6 + x5;
        diff53 = x6 - x5;
        sum17 = x4 + x7;
        diff17 = x4 - x7;
        x7 = sum17 + sum35;
        inner = (sum17 - sum35) * 1.414213562f;
        rotate = (diff53 + diff17) * 1.847759065f;
        outer = 1.082392200f * diff17 - rotate;
        diff = -2.613125930f * diff53 + rotate;
        x6 = diff - x7;
        x5 = inner - x6;
        x4 = outer + x5;

        column[0] = x0 + x7;
        column[56] = x0 - x7;
        column[8] = x1 + x6;
        column[48] = x1 - x6;
        column[16] = x2 + x5;
        column[40] = x2 - x5;
        column[32] = x3 + x4;
        column[24] = x3 - x4;
        ++input;
        ++multipliers;
        ++column;
    }

    column = workspace;
    for (lineIndex = 0; lineIndex < DCTWidth; ++lineIndex)
    {
        output = rows[lineIndex] + outputColumn;

        outer = column[0] + column[4];
        inner = column[0] - column[4];
        sum = column[2] + column[6];
        diff = (column[2] - column[6]) * 1.414213562f - sum;
        x0 = outer + sum;
        x3 = outer - sum;
        x1 = inner + diff;
        x2 = inner - diff;

        sum35 = column[5] + column[3];
        diff53 = column[5] - column[3];
        sum17 = column[1] + column[7];
        diff17 = column[1] - column[7];
        x7 = sum17 + sum35;
        inner = (sum17 - sum35) * 1.414213562f;
        rotate = (diff53 + diff17) * 1.847759065f;
        outer = 1.082392200f * diff17 - rotate;
        diff = -2.613125930f * diff53 + rotate;
        x6 = diff - x7;
        x5 = inner - x6;
        x4 = outer + x5;

        output[0] = range[((static_cast<int>(x0 + x7) + 4) >> 3) & SampleMask];
        output[7] = range[((static_cast<int>(x0 - x7) + 4) >> 3) & SampleMask];
        output[1] = range[((static_cast<int>(x1 + x6) + 4) >> 3) & SampleMask];
        output[6] = range[((static_cast<int>(x1 - x6) + 4) >> 3) & SampleMask];
        output[2] = range[((static_cast<int>(x2 + x5) + 4) >> 3) & SampleMask];
        output[5] = range[((static_cast<int>(x2 - x5) + 4) >> 3) & SampleMask];
        output[4] = range[((static_cast<int>(x3 + x4) + 4) >> 3) & SampleMask];
        output[3] = range[((static_cast<int>(x3 - x4) + 4) >> 3) & SampleMask];
        column += DCTWidth;
    }
}
