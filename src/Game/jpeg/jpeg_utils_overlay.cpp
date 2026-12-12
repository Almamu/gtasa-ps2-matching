#include "jpeglib.h"

#include <string.h>

extern "C"
{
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
