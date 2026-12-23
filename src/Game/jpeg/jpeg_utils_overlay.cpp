#include "jpeglib.h"

#include <string.h>

extern "C"
{
// the zigzag order's natural-order position of each coefficient, and 16 more entries of 63 past the end for a corrupt
// run length to land on, as libjpeg's jutils.c has it (0x8A2A10). extern: a C++ const is the file's own otherwise,
// and the marker reader and the Huffman decoder read it
extern const int jpeg_natural_order[80] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63
};

long long jdiv_round_up(long long value, long long divisor)
{
    return (value + divisor - 1) / divisor;
}

long long jround_up(long long value, long long divisor)
{
    value += divisor - 1;
    return value - value % divisor;
}

void jcopy_sample_rows(JSAMPARRAY input, int sourceRow, JSAMPARRAY output, int destRow, int rows, JDIMENSION columns)
{
    const size_t count = columns * sizeof(JSAMPLE);
    input += sourceRow;
    output += destRow;
    for (int row = rows; row > 0; --row)
    {
        JSAMPROW source = *input++;
        JSAMPROW destination = *output++;
        memcpy(destination, source, count);
    }
}

void jzero_far(void *target, size_t bytes)
{
    memset(target, 0, bytes);
}
}
